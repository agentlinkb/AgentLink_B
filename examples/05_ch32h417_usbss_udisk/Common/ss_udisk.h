/********************************** (C) COPYRIGHT *******************************
 * File Name          : ss_udisk.h
 * Description        : USB3.0 (USBSS) HOST 读 U 盘应用 + SWD 可见邮箱 (Mailbox)
 *
 * 设计要点:
 *   1. 目标板只接了 SWDIO/SWCLK，没有串口，因此所有运行状态、日志与读出的
 *      数据样本全部落在固定地址 0x200DC000 的邮箱结构里 (V5F RAM 顶部, 调试器实测可达)，PC 侧通过
 *      AgentLink 调试链路 (rvswio / OpenOCD) 直接读内存即可观测。
 *   2. 严禁调用 GPIO_Remap_SWJ_Disable —— EVT 官方示例会关掉调试口，
 *      一旦烧进去远程调试链路就永久失联，本工程刻意去掉该调用。
 *******************************************************************************/
#ifndef __SS_UDISK_H
#define __SS_UDISK_H

#include <stdint.h>
#include "ch32h417.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------- 邮箱固定地址 (V5F RAM 顶部, 链接脚本已保留 8KB) ------------- */
#ifndef SS_MB_ADDR
#define SS_MB_ADDR          0x200DC000U
#endif
#define SS_MB_MAGIC         0x53534D42U     /* "SSMB" */
#define SS_MB_LOG_SIZE      1536
#define SS_MB_MAX_FILES     16

/* ---------------- 状态机 ---------------- */
#define SS_ST_BOOT              0u
#define SS_ST_HW_INIT           1u
#define SS_ST_WAIT_ATTACH       2u
#define SS_ST_ENUM              3u
#define SS_ST_MS_INIT           4u
#define SS_ST_READ_MBR          5u
#define SS_ST_READ_DBR          6u
#define SS_ST_LIST_ROOT         7u
#define SS_ST_READ_FILE         8u
#define SS_ST_DONE              9u
#define SS_ST_WAIT_DISCONNECT  10u

/* ---------------- 链路速率 ---------------- */
#define SS_SPEED_NONE           0u
#define SS_SPEED_U20            1u
#define SS_SPEED_U30            2u

typedef struct {
    uint32_t size;                          /* 文件字节数 */
    uint32_t cluster;                       /* 首簇号 */
    uint8_t  attr;                          /* FAT 属性字节 */
    uint8_t  reserved[3];
    char     name[32];                      /* 已合并 LFN，无 LFN 时退化为 8.3 */
} ss_file_ent_t;

typedef struct {
    /* ---- 0x000 头部与总览 ---- */
    volatile uint32_t magic;                /* +0x00 SS_MB_MAGIC */
    volatile uint32_t heartbeat;            /* +0x04 主循环自增，证明固件活着 */
    volatile uint32_t state;                /* +0x08 状态机 SS_ST_* */
    volatile uint32_t last_err;             /* +0x0C 最近一次失败返回值 */
    volatile uint32_t link_speed;           /* +0x10 SS_SPEED_* */
    volatile uint32_t attach_cnt;           /* +0x14 累计插入次数 */
    volatile uint32_t enum_ok;              /* +0x18 枚举成功次数 */
    volatile uint32_t ms_init_ok;           /* +0x1C MSC 初始化成功次数 */

    /* ---- 0x20 磁盘信息 ---- */
    volatile uint32_t disk_maxlun;          /* +0x20 */
    volatile uint32_t disk_capacity;        /* +0x24 总扇区数 */
    volatile uint32_t disk_secsize;         /* +0x28 扇区字节数 */
    volatile uint32_t fat_type;             /* +0x2C 12/16/32，0=未识别 */
    volatile uint32_t part_start_lba;       /* +0x30 分区起始 LBA */
    volatile uint32_t root_lba;             /* +0x34 根目录起始 LBA */
    volatile uint32_t data_lba;             /* +0x38 数据区起始 LBA */
    volatile uint32_t sec_per_clus;         /* +0x3C */

    /* ---- 0x40 读取统计 ---- */
    volatile uint32_t dir_entries;          /* +0x40 已扫描目录项数 */
    volatile uint32_t files_listed;         /* +0x44 已收录文件数 */
    volatile uint32_t sectors_read;         /* +0x48 成功读出的扇区数 */
    volatile uint32_t read_fail;            /* +0x4C 读失败次数 */
    volatile uint32_t file_bytes;           /* +0x50 已抓取的文件头样本字节数 */
    volatile uint32_t sample_lba;           /* +0x54 最近一次读的 LBA */
    volatile uint32_t log_len;              /* +0x58 日志有效字节数 */
    volatile uint32_t log_wrapped;          /* +0x5C 日志是否回卷 */
    volatile uint32_t dbg[8];               /* +0x60 临时观测位 */

    /* ---- 0x80 数据区 ---- */
    char     log[SS_MB_LOG_SIZE];           /* +0x80 */
    uint8_t  mbr[512];                      /* +0x680 LBA0 / 分区表 */
    uint8_t  dbr[512];                      /* +0x880 引导记录 BPB */
    uint8_t  dir_sample[512];               /* +0xA80 根目录首扇区 */
    uint8_t  file_head[512];                /* +0xC80 首个文件头 512B */
    ss_file_ent_t files[SS_MB_MAX_FILES];   /* +0xE80 */
} ss_mailbox_t;

#define SS_MB   ((ss_mailbox_t *)SS_MB_ADDR)

/* ---------------- 接口 ---------------- */
void ss_mb_init(void);
void ss_log(const char *s);
void ss_log_u32(const char *tag, uint32_t val);
void ss_log_hex(const char *tag, const uint8_t *p, uint32_t n);

/* USBSS HOST 主扫描流程：一次调用完成 插入检测->枚举->MSC->读盘->列目录 */
void ss_udisk_scan_once(void);

/* MSC 层依赖的毫秒/微秒延时 (EVT 里由 CH32H417UFI.c 提供，本工程自带) */
void mDelaymS(uint16_t n);
void mDelayuS(uint16_t n);

#ifdef __cplusplus
}
#endif
#endif
