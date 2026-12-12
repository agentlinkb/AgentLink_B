#include "stm32l5xx.h"
#include <stdint.h>

/*
 * STM32L562E-DK Board User LEDs:
 *   LD4 (Green)  : PD3
 *   LD5 (Orange) : PD4
 *   LD6 (Red)    : PD1
 *   LD7 (Blue)   : PD2
 */

static void delay_ms(uint32_t ms) {
    while (ms-- > 0U) {
        for (volatile uint32_t i = 0; i < 2000U; ++i) {
            __NOP();
        }
    }
}

static void leds_init(void) {
    /* 1. 使能 GPIOD 外设时钟 */
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIODEN;

    /* 2. 配置 PD1, PD2, PD3, PD4 为通用推挽输出 (MODER = 01) */
    /* 清除 PD1..PD4 的模式位 (bits 2..9) */
    GPIOD->MODER &= ~( (3U << (1 * 2)) |
                       (3U << (2 * 2)) |
                       (3U << (3 * 2)) |
                       (3U << (4 * 2)) );

    /* 设置为输出模式 (01) */
    GPIOD->MODER |=  ( (1U << (1 * 2)) |
                       (1U << (2 * 2)) |
                       (1U << (3 * 2)) |
                       (1U << (4 * 2)) );

    /* 推挽输出 (OTYPER = 0), 低速 (OSPEEDR = 00), 无上下拉 (PUPDR = 00) */
    GPIOD->OTYPER &= ~( (1U << 1) | (1U << 2) | (1U << 3) | (1U << 4) );
    GPIOD->PUPDR  &= ~( (3U << (1 * 2)) |
                        (3U << (2 * 2)) |
                        (3U << (3 * 2)) |
                        (3U << (4 * 2)) );

    /* 初始全灭 (置低电平) */
    GPIOD->BSRR = ((1U << 1) | (1U << 2) | (1U << 3) | (1U << 4)) << 16;
}

int main(void) {
    leds_init();

    while (1) {
        /* 流水灯效果：依次点亮 PD1 -> PD2 -> PD3 -> PD4 */
        GPIOD->BSRR = (1U << 1); /* 点亮 Red */
        delay_ms(150);
        GPIOD->BSRR = (1U << (1 + 16)); /* 熄灭 Red */

        GPIOD->BSRR = (1U << 2); /* 点亮 Blue */
        delay_ms(150);
        GPIOD->BSRR = (1U << (2 + 16)); /* 熄灭 Blue */

        GPIOD->BSRR = (1U << 3); /* 点亮 Green */
        delay_ms(150);
        GPIOD->BSRR = (1U << (3 + 16)); /* 熄灭 Green */

        GPIOD->BSRR = (1U << 4); /* 点亮 Orange */
        delay_ms(150);
        GPIOD->BSRR = (1U << (4 + 16)); /* 熄灭 Orange */
    }

    return 0;
}
