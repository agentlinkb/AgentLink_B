/**
 * AgentLink BSP bring-up demo for GigaDevice GD32F407 (Cortex-M4F).
 *
 * PlatformIO env : gd32f407 (community "gd32" platform, SPL framework)
 * Console        : USART0 TX = PA9 (AF7) @ 115200-8-N-1
 *
 * Demonstrates the minimal GD32 platform capability path:
 *   - system clock HXTAL -> PLL 168 MHz (system_gd32f4xx.c)
 *   - RCU / GPIO / USART init via SPL
 *   - SysTick-based heartbeat over UART
 */

#include "gd32f4xx.h"

#include <stdint.h>

#define CONSOLE_BAUDRATE 115200U

static volatile uint32_t s_tick_ms;

void SysTick_Handler(void)
{
    s_tick_ms++;
}

static void delay_ms(uint32_t ms)
{
    const uint32_t t0 = s_tick_ms;
    while ((uint32_t)(s_tick_ms - t0) < ms) {
    }
}

static void uart_putc(char value)
{
    usart_data_transmit(USART0, (uint8_t)value);
    while (RESET == usart_flag_get(USART0, USART_FLAG_TBE)) {
    }
}

static void uart_puts(const char *text)
{
    while (*text != '\0') {
        uart_putc(*text++);
    }
}

static void uart_put_u32(uint32_t value)
{
    char digits[10];
    uint32_t count = 0U;

    do {
        digits[count++] = (char)('0' + (value % 10U));
        value /= 10U;
    } while (value != 0U);

    while (count > 0U) {
        uart_putc(digits[--count]);
    }
}

static void uart_init(void)
{
    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_USART0);

    /* PA9 -> USART0_TX, AF7, push-pull */
    gpio_af_set(GPIOA, GPIO_AF_7, GPIO_PIN_9);
    gpio_mode_set(GPIOA, GPIO_MODE_AF, GPIO_PUPD_PULLUP, GPIO_PIN_9);
    gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_9);

    usart_deinit(USART0);
    usart_baudrate_set(USART0, CONSOLE_BAUDRATE);
    usart_word_length_set(USART0, USART_WL_8BIT);
    usart_stop_bit_set(USART0, USART_STB_1BIT);
    usart_parity_config(USART0, USART_PM_NONE);
    usart_transmit_config(USART0, USART_TRANSMIT_ENABLE);
    usart_receive_config(USART0, USART_RECEIVE_ENABLE);
    usart_enable(USART0);
}

int main(void)
{
    uint32_t heartbeat = 0U;

    SysTick_Config(SystemCoreClock / 1000U);
    uart_init();

    uart_puts("\r\nAgentLink GD32F407 BSP bring-up OK\r\n");
    uart_puts("core=Cortex-M4F sysclk=");
    uart_put_u32(SystemCoreClock);
    uart_puts(" Hz flash=1024KB ram=192KB+64CCM\r\n");

    for (;;) {
        delay_ms(1000U);
        uart_puts("hb ");
        uart_put_u32(++heartbeat);
        uart_puts("\r\n");
    }
}
