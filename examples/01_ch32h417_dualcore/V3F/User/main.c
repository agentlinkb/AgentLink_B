#include "debug.h"
#include <stdio.h>

int main(void) {
    /* 初始化系统时钟 (HSE 25MHz -> 400MHz PLL) */
    SystemInit();
    SystemAndCoreClockUpdate();
    Delay_Init();
    
    /* 唤醒主核 V5F (镜像起始地址 0x00010000) */
    NVIC_WakeUp_V5F(0x00010000);

    /* 停止取指进入等待状态，释放所有总线与外设给 V5F */
    while (1) {
        __asm__ volatile ("wfi");
    }
}
