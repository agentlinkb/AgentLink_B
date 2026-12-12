/*******************************************************************************
 * main.c - MA-74 (CH32H417 V5F) Dual-Core Firmware
 * SymbIO LOG/DIAG output via UART6 (PC COM7) & SWDIO
 *******************************************************************************/
#include "debug.h"
#include "symbio_ring.h"
#include "net_lwip.h"
#include <stdio.h>

volatile uint32_t g_tick_ms    = 0;
volatile uint32_t g_log_count  = 0;
volatile uint32_t g_loop_count = 0;

void Start_V3F_Core(void)
{
    NVIC_WakeUp_V3F(0x00000000);
}

int main(void)
{
    SystemAndCoreClockUpdate();
    Delay_Init();

    /* Initialize SymbIO ring buffer */
    symbio_ring_init();

    /* Initialize UART6 hardware port (115200 baud -> PC COM7) */
    uart6_init(115200);

    /* V3F slave core is already running (it is the boot core) */

    /* LED indicators: PA1 and EVT board onboard PB1 */
    RCC_HB2PeriphClockCmd(RCC_HB2Periph_GPIOA | RCC_HB2Periph_GPIOB, ENABLE);
    GPIO_InitTypeDef GPIO_InitStructure = {0};
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_1;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_High;
    GPIO_Init(GPIOA, &GPIO_InitStructure);
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    /* Boot banner: output as SymbIO frame to UART6 and ring */
    MA74_LOG("=== MA-74 SymbIO LOG over UART6 (COM7) & SWDIO ready ===");
    MA74_LOG("UART6: PC10(TX), PC11(RX) @ 115200bps");
    MA74_LOG("SystemCoreClock=%lu Hz", (unsigned long)SystemCoreClock);

    /* Initialize Ethernet and LWIP network stack */
    net_init();

    uint32_t last_log_ms  = 0;
    uint32_t last_stat_ms = 0;
    uint32_t led_state    = 0;

    while (1) {
        Delay_Ms(1);
        g_tick_ms++;
        g_loop_count++;
        symbio_set_ms(g_tick_ms);

        /* Poll network packets and timers */
        net_poll();

        /* Every 500ms: emit a DIAG frame to UART6 and ring */
        if ((g_tick_ms - last_log_ms) >= 500) {
            last_log_ms = g_tick_ms;
            g_log_count++;

            MA74_LOG("[DIAG] t=%lums cnt=%lu loop=%lu core=V5F",
                     (unsigned long)g_tick_ms,
                     (unsigned long)g_log_count,
                     (unsigned long)g_loop_count);

            led_state ^= 1u;
            GPIO_WriteBit(GPIOA, GPIO_Pin_1,
                          led_state ? Bit_SET : Bit_RESET);
            GPIO_WriteBit(GPIOB, GPIO_Pin_1,
                          led_state ? Bit_SET : Bit_RESET);
        }

        /* Every 10s: emit status frame */
        if ((g_tick_ms - last_stat_ms) >= 10000) {
            last_stat_ms = g_tick_ms;
            MA74_LOG("[STAT] uptime=%lus ring_head=%lu ring_tail=%lu",
                     (unsigned long)(g_tick_ms / 1000),
                     (unsigned long)g_symbio_ring_ptr->head,
                     (unsigned long)g_symbio_ring_ptr->tail);
        }
    }
}
