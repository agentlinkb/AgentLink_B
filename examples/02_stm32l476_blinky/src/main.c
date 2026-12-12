#include "stm32l4xx.h"

#include <stdint.h>

/*
 * NUCLEO-L476RG ST Morpho:
 *   CN10.35 = PA2 / USART2_TX (AF7)
 *   CN10.37 = PA3 / USART2_RX (AF7)
 */
#define UART_BAUD_DIV_16MHZ_115200 139U

static void delay_ms(uint32_t ms) {
    while (ms-- > 0U) {
        for (volatile uint32_t i = 0; i < 2000U; ++i) {
            __NOP();
        }
    }
}

static void uart_putc(char value) {
    while ((USART2->ISR & USART_ISR_TXE) == 0U) {
    }
    USART2->TDR = (uint8_t)value;
}

static void uart_puts(const char *text) {
    while (*text != '\0') {
        uart_putc(*text++);
    }
}

static void uart_put_u32(uint32_t value) {
    char digits[10];
    uint32_t count = 0;

    do {
        digits[count++] = (char)('0' + (value % 10U));
        value /= 10U;
    } while (value != 0U);

    while (count > 0U) {
        uart_putc(digits[--count]);
    }
}

static void uart_put_hex8(uint8_t value) {
    static const char hex[] = "0123456789ABCDEF";

    uart_putc(hex[value >> 4]);
    uart_putc(hex[value & 0x0FU]);
}

static void uart_init(void) {
    RCC->CR |= RCC_CR_HSION;
    while ((RCC->CR & RCC_CR_HSIRDY) == 0U) {
    }

    RCC->CCIPR = (RCC->CCIPR & ~RCC_CCIPR_USART2SEL) |
                 RCC_CCIPR_USART2SEL_1;
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;
    RCC->APB1ENR1 |= RCC_APB1ENR1_USART2EN;

    GPIOA->MODER =
        (GPIOA->MODER & ~((3U << GPIO_MODER_MODE2_Pos) |
                          (3U << GPIO_MODER_MODE3_Pos))) |
        (2U << GPIO_MODER_MODE2_Pos) |
        (2U << GPIO_MODER_MODE3_Pos);
    GPIOA->OSPEEDR |= (3U << GPIO_OSPEEDR_OSPEED2_Pos) |
                      (3U << GPIO_OSPEEDR_OSPEED3_Pos);
    GPIOA->PUPDR =
        (GPIOA->PUPDR & ~(3U << GPIO_PUPDR_PUPD3_Pos)) |
        (1U << GPIO_PUPDR_PUPD3_Pos);
    GPIOA->AFR[0] =
        (GPIOA->AFR[0] & ~((0xFU << GPIO_AFRL_AFSEL2_Pos) |
                           (0xFU << GPIO_AFRL_AFSEL3_Pos))) |
        (7U << GPIO_AFRL_AFSEL2_Pos) |
        (7U << GPIO_AFRL_AFSEL3_Pos);

    USART2->BRR = UART_BAUD_DIV_16MHZ_115200;
    USART2->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_UE;
}

static void led_init(void) {
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;
    GPIOA->MODER =
        (GPIOA->MODER & ~(3U << GPIO_MODER_MODE5_Pos)) |
        (1U << GPIO_MODER_MODE5_Pos);
    GPIOA->OTYPER &= ~(1U << 5);
}

int main(void) {
    uint32_t heartbeat = 0;

    led_init();
    uart_init();
    delay_ms(50);

    uart_puts("\r\n[STM32-UART] READY USART2 CN10.35(TX)/CN10.37(RX) 115200 8N1\r\n");

    for (;;) {
        for (uint32_t tick = 0; tick < 100U; ++tick) {
            if ((USART2->ISR & USART_ISR_RXNE) != 0U) {
                uint8_t value = (uint8_t)USART2->RDR;

                uart_puts("[STM32-ECHO] 0x");
                uart_put_hex8(value);
                uart_puts(" '");
                if (value >= 0x20U && value <= 0x7EU) {
                    uart_putc((char)value);
                } else {
                    uart_putc('.');
                }
                uart_puts("'\r\n");
            }
            delay_ms(10);
        }

        GPIOA->ODR ^= (1U << 5);
        uart_puts("[STM32-HB #");
        uart_put_u32(heartbeat++);
        uart_puts("]\r\n");
    }
}
