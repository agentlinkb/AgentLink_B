/********************************** (C) COPYRIGHT *******************************
 * File Name          : ch32h417_it.c  (V5F)
 * Description        : 异常入口。异常时不复位，而是挂住并把现场写进邮箱，
 *                      便于 PC 侧经 SWD 直接 halt 观察 (EVT 原版是直接软复位，
 *                      会把死机现场冲掉)。
 *******************************************************************************/
#include "ch32h417_it.h"
#include "ss_udisk.h"

void NMI_Handler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void HardFault_Handler(void) __attribute__((interrupt("WCH-Interrupt-fast")));

void NMI_Handler(void)
{
    SS_MB->state = 0xDEAD0001u;
    for (;;) { }
}

void HardFault_Handler(void)
{
    /* 记录现场后自旋：PC 侧可用 rvswio/OpenOCD 读 mepc、mcause 与邮箱 */
    SS_MB->state = 0xDEAD0002u;
    __asm__ volatile ("csrr %0, 0x341" : "=r"(SS_MB->dbg[7]));   /* mepc */
    for (;;) { }
}
