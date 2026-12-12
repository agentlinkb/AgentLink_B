#include "lwip/opt.h"
#include "lwip/arch.h"
#include "arch/sys_arch.h"
#include "debug.h"

extern volatile uint32_t g_tick_ms;

u32_t sys_now(void)
{
    return g_tick_ms;
}

#if SYS_LIGHTWEIGHT_PROT
sys_prot_t sys_arch_protect(void)
{
    uint32_t mstatus = __get_MSTATUS();
    __disable_irq();
    return (mstatus & (1 << 3)) ? 1 : 0; /* MIE bit */
}

void sys_arch_unprotect(sys_prot_t pval)
{
    if (pval) {
        __enable_irq();
    }
}
#endif
