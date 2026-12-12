/********************************** (C) COPYRIGHT *******************************
 * File Name          : main.c  (V5F 大核)
 * Description        : CH32H417 USB3.0 (USBSS) HOST 直读 U 盘
 *
 * @Note
 *   观测面只有 SWDIO/SWCLK，没有串口，因此所有状态、日志与读出的数据样本
 *   都写入固定地址邮箱 (SS_MB_ADDR = 0x200E2000)，PC 侧经 AgentLink 调试链路
 *   直接读内存即可。
 *   严禁调用 GPIO_Remap_SWJ_Disable：EVT 官方示例会关掉调试口，本工程刻意删除，
 *   否则一次烧录就永久失去远程调试能力。
 *******************************************************************************/
#include "debug.h"
#include "ss_udisk.h"
#include "ch32h417_usbss_host.h"
#include "ch32h417_usbhs_host.h"
#include "ch32h417_enum.h"

static void ss_hw_init(void)
{
    /* USB3.0 PLL / 时钟 / PIPE */
    USBSS_PLL_Init(ENABLE);
    RCC_HBPeriphClockCmd(RCC_HBPeriph_USBSS, ENABLE);
    RCC_PIPECmd(ENABLE);

    gDeviceConnectstatus = 0;
    gDeviceUsbType = 0;

    NVIC_EnableIRQ(USBSS_LINK_IRQn);
    USBSSH_Init();
    USBHS_Host_Init(ENABLE);

    /* USB HOST 控制器复位 (等价 EVT 示例 Reset_Special_Processing) */
    USBHSH->PORT_TEST_CT |= (1 << 1);
    Delay_Ms(100);
    USBHSH->PORT_TEST_CT &= ~(1 << 1);
    USBHS_Host_Init(DISABLE);
    USBHS_Host_Init(ENABLE);
}

int main(void)
{
    SystemAndCoreClockUpdate();
    Delay_Init();

    ss_mb_init();
    SS_MB->state = SS_ST_HW_INIT;
    ss_log("ss_udisk boot");

    ss_hw_init();
    ss_log("hw init done");

    for (;;) {
        ss_udisk_scan_once();
        Delay_Ms(10);
    }
}
