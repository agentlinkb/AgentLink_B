/********************************** (C) COPYRIGHT *******************************
 * File Name          : ss_udisk.c
 * Description        : USBSS(USB3.0) HOST 直读 U 盘 + FAT 目录解析 + SWD 邮箱
 *
 * 参考: WCH EVT EXAM/USBSS/HOST/Host_SS_Access_Sector
 * 差异: 1) 不关闭 SWD 调试口 (GPIO_Remap_SWJ_Disable 已删除)
 *       2) 所有 printf 改为写入固定地址邮箱，便于纯 SWD 连线时观测
 *       3) 自带 FAT12/16/32 + LFN 目录解析，不依赖闭源 libRV3UFI.a
 *******************************************************************************/
#include <string.h>
#include "ss_udisk.h"
#include "ch32h417_usbss_host.h"
#include "ch32h417_usbhs_host.h"
#include "ch32h417_enum.h"
#include "ch32h417_udisk.h"

void TIM1_UP_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));

/* ------------------------------------------------------------------ */
/* 基础工具                                                            */
/* ------------------------------------------------------------------ */
void mDelaymS(uint16_t n) { Delay_Ms(n); }
void mDelayuS(uint16_t n) { Delay_Us(n); }

static inline uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | ((uint16_t)p[1] << 8)); }
static inline uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

void ss_mb_init(void)
{
    ss_mailbox_t *mb = SS_MB;
    memset((void *)mb, 0, sizeof(*mb));
    mb->magic = SS_MB_MAGIC;
    mb->state = SS_ST_BOOT;
    mb->log_len = 0;
}

void ss_log(const char *s)
{
    ss_mailbox_t *mb = SS_MB;
    int n = strlen(s);
    if (n <= 0) return;
    if (mb->log_len + (uint32_t)n + 2 >= SS_MB_LOG_SIZE) {
        /* 空间不足：整体前移一半，保留最近日志 */
        uint32_t keep = SS_MB_LOG_SIZE / 2;
        memmove((void *)mb->log, (const void *)mb->log + (mb->log_len - keep), keep);
        mb->log_len = keep;
        mb->log_wrapped = 1;
    }
    memcpy((void *)&mb->log[mb->log_len], s, (uint32_t)n);
    mb->log_len += (uint32_t)n;
    mb->log[mb->log_len++] = '\n';
    mb->log[mb->log_len] = '\0';
}

void ss_log_u32(const char *tag, uint32_t val)
{
    char buf[24];
    int i = 0;
    ss_log(tag);
    if (val == 0) { buf[i++] = '0'; }
    else {
        char tmp[12];
        int t = 0;
        while (val && t < 12) { tmp[t++] = (char)('0' + (val % 10u)); val /= 10u; }
        while (t) buf[i++] = tmp[--t];
    }
    buf[i] = '\0';
    ss_log(buf);
}

void ss_log_hex(const char *tag, const uint8_t *p, uint32_t n)
{
    static const char hex[] = "0123456789abcdef";
    char buf[8];
    uint32_t i;
    ss_log(tag);
    for (i = 0; i < n; i++) {
        buf[0] = ' '; buf[1] = hex[p[i] >> 4]; buf[2] = hex[p[i] & 0x0F]; buf[3] = '\0';
        ss_log(buf);
    }
}

/* ------------------------------------------------------------------ */
/* U2.0-only 设备兜底定时器 (与 EVT 示例一致)                           */
/* ------------------------------------------------------------------ */
void TIM1_UP_IRQHandler(void)
{
    if (TIM_GetITStatus(TIM1, TIM_IT_Update) == SET) {
        if ((gDeviceConnectstatus == USB_INT_CONNECT_U20) || (gDeviceConnectstatus == USB_INT_DISCONNECT)) {
            USBSS_Endp_Disable();
            gDeviceConnectstatus = USB_INT_CONNECT;
            gDeviceUsbType = USB_U20_SPEED;
            SS_MB->link_speed = SS_SPEED_U20;
            ss_log("fallback U20");
        }
    }
    TIM_ClearITPendingBit(TIM1, TIM_IT_Update);
    TIM_ITConfig(TIM1, TIM_IT_Update, DISABLE);
    TIM_Cmd(TIM1, DISABLE);
}

static void ss_tim1_fallback(uint16_t arr, uint16_t psc)
{
    TIM_TimeBaseInitTypeDef ts = {0};

    RCC_HB2PeriphClockCmd(RCC_HB2Periph_TIM1, ENABLE);
    ts.TIM_Period = arr;
    ts.TIM_Prescaler = psc;
    ts.TIM_ClockDivision = TIM_CKD_DIV1;
    ts.TIM_CounterMode = TIM_CounterMode_Up;
    ts.TIM_RepetitionCounter = 50;
    TIM_TimeBaseInit(TIM1, &ts);
    TIM_ClearITPendingBit(TIM1, TIM_IT_Update);
    NVIC_SetPriority(TIM1_UP_IRQn, 0);
    NVIC_EnableIRQ(TIM1_UP_IRQn);
    TIM_ITConfig(TIM1, TIM_IT_Update, ENABLE);
    TIM_Cmd(TIM1, ENABLE);
}

/* ------------------------------------------------------------------ */
/* 扇区读取封装                                                        */
/* ------------------------------------------------------------------ */
static uint8_t ss_read_lba(uint32_t lba, uint16_t cnt, uint8_t *buf)
{
    uint8_t s;

    SS_MB->sample_lba = lba;
    s = MS_ReadSector(lba, cnt, buf);
    if (s == USB_OPERATE_SUCCESS) SS_MB->sectors_read += cnt;
    else SS_MB->read_fail++;
    return s;
}

/* ------------------------------------------------------------------ */
/* FAT 解析                                                            */
/* ------------------------------------------------------------------ */
static uint32_t s_fat_start_lba;
static uint32_t s_fat_cache_lba = 0xFFFFFFFFu;
static uint8_t  s_fat_cache[512];

static uint32_t ss_fat_next(uint32_t clus)
{
    ss_mailbox_t *mb = SS_MB;
    uint32_t byte_off, lba, idx;

    if (mb->fat_type == 32u)      { byte_off = clus * 4u; }
    else if (mb->fat_type == 16u) { byte_off = clus * 2u; }
    else                          { byte_off = (clus + (clus >> 1)); }

    lba = s_fat_start_lba + byte_off / 512u;
    idx = byte_off % 512u;

    if (lba != s_fat_cache_lba) {
        if (ss_read_lba(lba, 1, s_fat_cache) != USB_OPERATE_SUCCESS) return 0xFFFFFFFFu;
        s_fat_cache_lba = lba;
    }

    if (mb->fat_type == 32u)      return rd32(&s_fat_cache[idx]) & 0x0FFFFFFFu;
    if (mb->fat_type == 16u)      return rd16(&s_fat_cache[idx]);
    {
        uint32_t v = s_fat_cache[idx] | ((uint32_t)s_fat_cache[idx + 1] << 8) |
                     ((uint32_t)s_fat_cache[idx + 2] << 16);
        return (clus & 1u) ? (v >> 4) : (v & 0x0FFFu);
    }
}

static int ss_eoc(uint32_t v)
{
    if (SS_MB->fat_type == 32u) return v >= 0x0FFFFFF8u;
    if (SS_MB->fat_type == 16u) return v >= 0xFFF8u;
    return v >= 0xFF8u;
}

/* 把一条目录项的名字 (8.3 或已拼好的 LFN) 写入 out */
static void ss_short_name(const uint8_t *e, char *out)
{
    int o = 0, i;
    for (i = 0; i < 8 && e[i] != ' '; i++) out[o++] = (char)e[i];
    if (e[8] != ' ') {
        out[o++] = '.';
        for (i = 0; i < 3 && e[8 + i] != ' '; i++) out[o++] = (char)e[8 + i];
    }
    out[o] = '\0';
}

static void ss_lfn_chars(const uint8_t *e, char *out)
{
    static const uint8_t off[13] = {1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30};
    int i;
    for (i = 0; i < 13; i++) {
        uint16_t ch = rd16(&e[off[i]]);
        out[i * 2] = (char)(ch & 0xFF);
        out[i * 2 + 1] = (char)(ch >> 8);
    }
    out[26] = '\0';
}

/* 扫描一段目录数据，返回消费的字节数；*done 置 1 表示遇到目录结束标记 */
static uint32_t ss_scan_dir_block(const uint8_t *blk, uint32_t len, uint32_t *done)
{
    ss_mailbox_t *mb = SS_MB;
    char lfn[26 * 8 + 1];
    int lfn_cnt = 0;
    uint32_t off;

    lfn[0] = '\0';

    for (off = 0; off + 32 <= len; off += 32) {
        const uint8_t *e = &blk[off];
        uint8_t attr = e[11];

        mb->dir_entries++;

        if (e[0] == 0x00) { *done = 1; return off + 32; }
        if (e[0] == 0xE5) { lfn_cnt = 0; continue; }

        if (attr == 0x0F) {                       /* 长文件名片段 */
            uint8_t seq = e[0] & 0x3F;
            if (seq == 0x1F) {                    /* 序列首片 (名字开头) */
                lfn[0] = '\0';
                lfn_cnt = 0;
            }
            if (lfn_cnt + 13 <= 26 * 8) {
                char part[28];
                int base = (int)((seq > 0 ? seq - 1 : 0)) * 13;
                int i;
                ss_lfn_chars(e, part);
                if (base + 13 <= (int)sizeof(lfn)) {
                    for (i = 0; i < 13 && part[i * 2]; i++) {
                        if (base + i < 26 * 8) lfn[base + i] = part[i * 2];
                    }
                    lfn[base + i] = '\0';
                }
                if (seq > lfn_cnt) lfn_cnt = seq;
            }
            continue;
        }

        /* 普通文件/目录项 */
        if (!(attr & 0x10) && mb->files_listed < SS_MB_MAX_FILES) {
            ss_file_ent_t *f = &mb->files[mb->files_listed];
            uint32_t clus = ((uint32_t)e[26]) | ((uint32_t)e[27] << 8) |
                            ((uint32_t)e[20] << 16) | ((uint32_t)e[21] << 24);
            f->size = rd32(&e[28]);
            f->cluster = clus;
            f->attr = attr;
            if (lfn[0]) {
                int i = 0;
                while (lfn[i] && i < 31) { f->name[i] = lfn[i]; i++; }
                f->name[i] = '\0';
            } else {
                ss_short_name(e, f->name);
            }
            mb->files_listed++;
        }
        lfn_cnt = 0;
        lfn[0] = '\0';
    }
    return off;
}

static void ss_list_root(void)
{
    ss_mailbox_t *mb = SS_MB;
    static uint8_t blk[512];
    uint32_t done = 0;

    mb->state = SS_ST_LIST_ROOT;

    if (mb->fat_type == 16u || mb->fat_type == 12u) {
        uint32_t lba = mb->root_lba;
        uint32_t limit = 64u;                       /* 最多扫 32 个扇区的根目录 */
        uint32_t i;
        for (i = 0; i < limit && !done && mb->files_listed < SS_MB_MAX_FILES; i++) {
            if (ss_read_lba(lba + i, 1, blk) != USB_OPERATE_SUCCESS) return;
            if (i == 0) memcpy((void *)mb->dir_sample, blk, 512);
            ss_scan_dir_block(blk, 512, &done);
        }
    } else {
        uint32_t clus = mb->dbg[0];                 /* 根目录首簇暂存于 dbg[0] */
        uint32_t guard = 0;
        int first = 1;
        while (!done && clus >= 2u && guard++ < 4096u && mb->files_listed < SS_MB_MAX_FILES) {
            uint32_t lba = mb->data_lba + (clus - 2u) * mb->sec_per_clus;
            uint32_t s;
            for (s = 0; s < mb->sec_per_clus && !done && mb->files_listed < SS_MB_MAX_FILES; s++) {
                if (ss_read_lba(lba + s, 1, blk) != USB_OPERATE_SUCCESS) return;
                if (first) { memcpy((void *)mb->dir_sample, blk, 512); first = 0; }
                ss_scan_dir_block(blk, 512, &done);
            }
            clus = ss_fat_next(clus);
            if (ss_eoc(clus)) break;
        }
    }
    ss_log_u32("files:", mb->files_listed);
}

static void ss_grab_first_file(void)
{
    ss_mailbox_t *mb = SS_MB;
    uint32_t i;

    for (i = 0; i < mb->files_listed; i++) {
        if (mb->files[i].size > 0 && mb->files[i].cluster >= 2) {
            uint32_t lba = mb->data_lba + (mb->files[i].cluster - 2u) * mb->sec_per_clus;
            mb->state = SS_ST_READ_FILE;
            if (ss_read_lba(lba, 1, (uint8_t *)mb->file_head) == USB_OPERATE_SUCCESS) {
                mb->file_bytes = mb->files[i].size < 512u ? mb->files[i].size : 512u;
                ss_log("file data ok");
            } else {
                ss_log("file data FAIL");
            }
            return;
        }
    }
}

/* 解析分区表 (MBR / 保护性 GPT) 与 FAT 引导记录 */
static int ss_parse_volume(void)
{
    ss_mailbox_t *mb = SS_MB;
    uint32_t part = 0;
    uint32_t bps, spc, rsvd, nfats, rootcnt, fat_sz, totsec, root_sect, data_sect, clus_cnt;
    uint16_t sig;
    int i;

    mb->state = SS_ST_READ_MBR;
    if (ss_read_lba(0, 1, (uint8_t *)mb->mbr) != USB_OPERATE_SUCCESS) return -1;

    sig = rd16(&mb->mbr[510]);
    if (sig == 0xAA55u && mb->mbr[446 + 4] != 0xEEu) {
        for (i = 0; i < 4; i++) {
            const uint8_t *e = &mb->mbr[446 + 16 * i];
            uint8_t type = e[4];
            if (type == 0x00 || type == 0x05 || type == 0x0F) continue;
            if (type == 0x01 || type == 0x04 || type == 0x06 || type == 0x0B ||
                type == 0x0C || type == 0x0E || type == 0x0C || type == 0x27 ||
                type == 0x07) {
                part = rd32(&e[8]);
                if (part) break;
            }
        }
    } else if (mb->mbr[446 + 4] == 0xEEu) {
        /* 保护性 GPT：读 GPT 头 (LBA1) 与分区数组首扇区 */
        static uint8_t gpt[512];
        if (ss_read_lba(1, 1, gpt) == USB_OPERATE_SUCCESS &&
            gpt[0] == 'E' && gpt[1] == 'F' && gpt[2] == 'I' && gpt[3] == ' ') {
            uint32_t ent_lba = (uint32_t)rd32(&gpt[0x48]);
            if (ent_lba && ss_read_lba(ent_lba, 1, gpt) == USB_OPERATE_SUCCESS) {
                /* 第一个 Basic Data 分区起始 LBA 在 +0x20 */
                part = rd32(&gpt[0x20]);
                ss_log("gpt part");
            }
        }
    }
    mb->part_start_lba = part;

    mb->state = SS_ST_READ_DBR;
    if (ss_read_lba(part, 1, (uint8_t *)mb->dbr) != USB_OPERATE_SUCCESS) return -2;

    bps = rd16(&mb->dbr[11]);
    spc = mb->dbr[13];
    rsvd = rd16(&mb->dbr[14]);
    nfats = mb->dbr[16];
    rootcnt = rd16(&mb->dbr[17]);
    fat_sz = rd16(&mb->dbr[22]);
    if (fat_sz == 0) fat_sz = rd32(&mb->dbr[36]);
    totsec = rd16(&mb->dbr[19]);
    if (totsec == 0) totsec = rd32(&mb->dbr[32]);

    if (bps != 512u && bps != 1024u && bps != 4096u) { ss_log("no FAT bps"); return -3; }
    if (spc == 0u || rsvd == 0u || nfats == 0u || fat_sz == 0u) { ss_log("bad BPB"); return -4; }
    if (totsec == 0u) totsec = mb->disk_capacity;
    if (rd16(&mb->dbr[510]) != 0xAA55u) { ss_log("no DBR sig"); return -5; }

    root_sect = rootcnt ? (((uint32_t)rootcnt * 32u + bps - 1u) / bps) : 0u;
    data_sect = rsvd + nfats * fat_sz + root_sect;
    clus_cnt = (totsec > data_sect) ? ((totsec - data_sect) / spc) : 0u;

    if (rootcnt) mb->fat_type = (clus_cnt < 4085u) ? 12u : 16u;
    else         mb->fat_type = (clus_cnt < 65525u) ? 16u : 32u;

    s_fat_start_lba = part + rsvd;
    s_fat_cache_lba = 0xFFFFFFFFu;
    mb->sec_per_clus = spc;
    mb->data_lba = part + data_sect;
    mb->root_lba = part + data_sect;
    if (mb->fat_type == 32u) mb->dbg[0] = rd32(&mb->dbr[44]);   /* RootCluster */

    ss_log_u32("FAT", mb->fat_type);
    ss_log_u32("part", mb->part_start_lba);
    ss_log_u32("data", mb->data_lba);
    return 0;
}

/* ------------------------------------------------------------------ */
/* 主流程                                                              */
/* ------------------------------------------------------------------ */
void ss_udisk_scan_once(void)
{
    ss_mailbox_t *mb = SS_MB;
    static uint8_t buf[512];
    static uint8_t phase;                 /* 0=等插入 1=已连接 2=等拔出 */
    uint8_t s;

    mb->heartbeat++;

    /* --- USB2.0 插入事件检测 (与 EVT 示例一致) --- */
    if (USBHSH->PORT_STATUS_CHG & USBHS_UHIF_PORT_CONNECT) {
        USBHSH->PORT_STATUS_CHG = USBHS_UHIF_PORT_CONNECT;
        if (USBHSH->PORT_STATUS & USBHS_UHIS_PORT_CONNECT) {
            gDeviceUsbType = USB_U20_SPEED;
            gDeviceConnectstatus = USB_INT_CONNECT_U20;
            USBHSH->DEV_ADDR = 0x00;
            ss_tim1_fallback(200 - 1, 14400 - 1);
            mb->attach_cnt++;
            ss_log("U20 attach evt");
        }
    }

    if (phase == 2u) {
        mb->state = SS_ST_WAIT_DISCONNECT;
        if (gDeviceUsbType == USB_U20_SPEED &&
            (USBHSH->PORT_STATUS & USBHS_UHIS_PORT_CONNECT) == 0) {
            USBHSH->PORT_STATUS_CHG = 0xFF;
            gDeviceUsbType = 0;
            gDeviceConnectstatus = 0;
            phase = 0u;
            mb->link_speed = SS_SPEED_NONE;
            ss_log("disconnect");
            mDelaymS(100);
            USBSSH_Init();
        }
        return;
    }

    if (gDeviceConnectstatus != USB_INT_CONNECT) {
        mb->state = SS_ST_WAIT_ATTACH;
        return;
    }

    phase = 1u;

    /* --- 枚举 --- */
    mb->state = SS_ST_ENUM;
    if (gDeviceUsbType == USB_U30_SPEED) {
        mb->link_speed = SS_SPEED_U30;
        ss_log("U30 enum start");
        s = U30HSOT_Enumerate(buf);
    } else {
        mb->link_speed = SS_SPEED_U20;
        ss_log("U20 enum start");
        s = U20HSOT_Enumerate(buf);
    }
    mb->last_err = s;
    if (s != USB_INT_SUCCESS) {
        ss_log("enum FAIL");
        ss_log_u32("err", s);
        phase = 2u;
        return;
    }
    mb->enum_ok++;
    ss_log("enum OK");

    /* --- MSC 初始化 --- */
    mb->state = SS_ST_MS_INIT;
    s = MS_Init(buf);
    mb->last_err = s;
    if (s != USB_OPERATE_SUCCESS) {
        ss_log("MS_Init FAIL");
        ss_log_u32("err", s);
        phase = 2u;
        return;
    }
    mb->ms_init_ok++;
    mb->disk_maxlun = gDiskMaxLun;
    mb->disk_capacity = gDiskCapability;
    mb->disk_secsize = gDiskPerSecSize;
    ss_log("MS_Init OK");
    ss_log_u32("sectors", mb->disk_capacity);
    ss_log_u32("secsize", mb->disk_secsize);

    /* --- 读盘：分区/引导扇区/FAT/目录/文件样本 --- */
    if (ss_parse_volume() == 0) {
        ss_list_root();
        ss_grab_first_file();
    }
    mb->state = SS_ST_DONE;
    phase = 2u;
}
