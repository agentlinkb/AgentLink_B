/********************************** (C) COPYRIGHT *******************************
 * File Name          : ch32h417_it.c  (V3U)
 * Description        : Exception entries. Do not reset on fault: park the
 *                      core and record the scene in the mailbox so the PC
 *                      side can inspect it over SWD (EVT resets, which
 *                      destroys the crash scene).
 *******************************************************************************/
#include "ch32h417_it.h"
#include "ss_udisk.h"

void NMI_Handler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void HardFault_Handler(void) __attribute__((interrupt("WCH-Interrupt-fast")));

void NMI_Handler(void)
{
    SS_MB->state = 0xDEAD0001u;
    __asm__ volatile ("csrr %0, 0x341" : "=r"(SS_MB->dbg[7]));   /* mepc   */
    __asm__ volatile ("csrr %0, 0x342" : "=r"(SS_MB->dbg[6]));   /* mcause */
    for (;;) { }
}

void HardFault_Handler(void)
{
    SS_MB->state = 0xDEAD0002u;
    __asm__ volatile ("csrr %0, 0x341" : "=r"(SS_MB->dbg[7]));   /* mepc   */
    __asm__ volatile ("csrr %0, 0x342" : "=r"(SS_MB->dbg[6]));   /* mcause */
    __asm__ volatile ("csrr %0, 0x343" : "=r"(SS_MB->dbg[5]));   /* mtval  */
    for (;;) { }
}