/********************************** (C) COPYRIGHT *******************************
 * File Name          : main.c  (V3U - USBSS HOST on the V3F core, staged)
 * Description        : CH32H417 USB3.0 (USBSS) HOST read U-disk, single core.
 *
 * hart0 (V3F) is the only core the RVSWIO one-wire debug path can really drive
 * and the image is linked to run from RAM at 0x20100000, so the debugger just
 * downloads it there - no flash write, no boot-vector gamble.
 *
 * The stock handle_reset dies with mcause=2 (illegal instruction,
 * mtval=0xBC029073) on "csrw 0xBC0,t0": the QingKe prefetch/nesting/hw-stack
 * CSRs are not reliably writable on the V3F core.  startup_ch32h417_v3f.S now
 * attempts them behind a scratch trap that steps over the faulting word.
 *
 * Every risky bring-up step is gated by a control word the debugger pre-loads
 * before releasing hart0:
 *   SS_CTRL bit0 -> SystemInit() + SystemAndCoreClockUpdate()  (SYSCLK 400MHz)
 *   SS_CTRL bit1 -> ss_hw_init()  (USBSS PLL / PIPE / USBHS PHY reset)
 *   SS_CTRL bit2 -> ss_udisk_scan_once() in the main loop
 *
 * NEVER call GPIO_Remap_SWJ_Disable - it would kill remote debugging.
 *******************************************************************************/
#include "debug.h"
#include "ss_udisk.h"
#include "ch32h417_usbss_host.h"
#include "ch32h417_usbhs_host.h"
#include "ch32h417_enum.h"

/* Debugger-visible control/status block, right behind the 0x1140 mailbox and
 * still inside the reserved 8K SSMAIL window. */
#define SS_CTRL     (*(volatile uint32_t *)0x20119FF0u)
#define SS_STAGE    (*(volatile uint32_t *)0x20119FF4u)
#define SS_ERR      (*(volatile uint32_t *)0x20119FF8u)
#define SS_BOOT     (*(volatile uint32_t *)0x20119FFCu)

#define SS_CTRL_CLK     0x00000001u
#define SS_CTRL_HW      0x00000002u
#define SS_CTRL_UDISK   0x00000004u

static void ss_hw_init(void)
{
    SS_STAGE = 0x2010u; USBSS_PLL_Init(ENABLE);       SS_STAGE = 0x2100u;
    SS_STAGE = 0x2110u; RCC_HBPeriphClockCmd(RCC_HBPeriph_USBSS, ENABLE);
    SS_STAGE = 0x2120u; RCC_PIPECmd(ENABLE);          SS_STAGE = 0x2200u;

    gDeviceConnectstatus = 0;
    gDeviceUsbType = 0;

    SS_STAGE = 0x2210u; NVIC_EnableIRQ(USBSS_LINK_IRQn);
    SS_STAGE = 0x2220u; USBSSH_Init();                SS_STAGE = 0x2300u;
    SS_STAGE = 0x2310u; USBHS_Host_Init(ENABLE);      SS_STAGE = 0x2320u;

    /* USB HOST controller reset (same as EVT Reset_Special_Processing) */
    SS_STAGE = 0x2330u;
    USBHSH->PORT_TEST_CT |= (1 << 1);
    Delay_Ms(100);
    USBHSH->PORT_TEST_CT &= ~(1 << 1);
    SS_STAGE = 0x2340u;
    USBHS_Host_Init(DISABLE);
    USBHS_Host_Init(ENABLE);
    SS_STAGE = 0x2400u;
}

int main(void)
{
    uint32_t ctrl = SS_CTRL;

    SS_BOOT++;
    SS_STAGE = 0x1000u;
    if (ctrl & SS_CTRL_CLK) {
        SS_STAGE = 0x1100u;
        SystemInit();
        SS_STAGE = 0x1200u;
        SystemAndCoreClockUpdate();
    }
    SS_STAGE = 0x2000u;
    Delay_Init();

    ss_mb_init();
    SS_MB->state  = SS_ST_HW_INIT;
    SS_MB->dbg[0] = ctrl;
    SS_MB->dbg[1] = SystemCoreClock;
    SS_MB->dbg[2] = RCC->CFGR0;
    SS_MB->dbg[3] = RCC->PLLCFGR;
    SS_MB->dbg[4] = RCC->CTLR;
    ss_log("v3u boot");
    ss_log_u32("ctrl", ctrl);
    ss_log_u32("clk", SystemCoreClock);
    SS_STAGE = 0x3000u;

    if (ctrl & SS_CTRL_HW) {
        ss_hw_init();
        ss_log("hw done");
    }
    SS_MB->state = SS_ST_WAIT_ATTACH;
    SS_STAGE = 0x4000u;

    for (;;) {
        SS_MB->heartbeat++;
        if (ctrl & SS_CTRL_UDISK) {
            ss_udisk_scan_once();
        }
        Delay_Ms(10);
    }
}