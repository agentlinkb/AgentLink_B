/*******************************************************************************
 * symbio_ring.c - MA-74 SymbIO ring buffer & UART6 output implementation
 *******************************************************************************/
#include "symbio_ring.h"
#include "ch32h417.h"
#include "ch32h417_rcc.h"
#include "ch32h417_gpio.h"
#include "ch32h417_usart.h"
#include <string.h>
#include <stdarg.h>
#include <stdio.h>

/* Ring buffer at fixed AXI SRAM address 0x20000000 via linker section */
__attribute__((section(".symbio_ring"), used))
static symbio_ring_t g_symbio_ring_impl;

symbio_ring_t * const g_symbio_ring_ptr = &g_symbio_ring_impl;

static uint8_t   s_sn    = 0;
static uint32_t  s_ms    = 0;
static uint8_t   s_uart6_ready = 0;

void symbio_set_ms(uint32_t ms) { s_ms = ms; }
uint32_t symbio_get_ms(void)    { return s_ms; }

/* ------------------------------------------------------------------------
 * UART6 Hardware Driver (PC10=TX, PC11=RX -> COM7)
 * ------------------------------------------------------------------------ */
void uart6_init(uint32_t baudrate)
{
    GPIO_InitTypeDef  GPIO_InitStructure  = {0};
    USART_InitTypeDef USART_InitStructure = {0};

    /* Enable peripheral clocks: GPIOC, AFIO, USART6 */
    RCC_HB2PeriphClockCmd(RCC_HB2Periph_AFIO | RCC_HB2Periph_GPIOC, ENABLE);
    RCC_HB1PeriphClockCmd(RCC_HB1Periph_USART6, ENABLE);

    /* PC10: UART6_TX -> AF8 (Push-Pull Output) */
    GPIO_PinAFConfig(GPIOC, GPIO_PinSource10, GPIO_AF8);
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_10;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_Very_High;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF_PP;
    GPIO_Init(GPIOC, &GPIO_InitStructure);

    /* PC11: UART6_RX -> AF8 (Floating Input) */
    GPIO_PinAFConfig(GPIOC, GPIO_PinSource11, GPIO_AF8);
    GPIO_InitStructure.GPIO_Pin  = GPIO_Pin_11;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOC, &GPIO_InitStructure);

    /* USART6 Configuration */
    USART_InitStructure.USART_BaudRate            = baudrate ? baudrate : 115200;
    USART_InitStructure.USART_WordLength          = USART_WordLength_8b;
    USART_InitStructure.USART_StopBits            = USART_StopBits_1;
    USART_InitStructure.USART_Parity              = USART_Parity_No;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Mode                = USART_Mode_Tx | USART_Mode_Rx;

    USART_Init(USART6, &USART_InitStructure);
    USART_Cmd(USART6, ENABLE);

    s_uart6_ready = 1;
}

void uart6_send_buf(const uint8_t *buf, uint16_t len)
{
    if (!s_uart6_ready || !buf || len == 0) return;
    for (uint16_t i = 0; i < len; i++) {
        uint32_t to = 100000;
        while (USART_GetFlagStatus(USART6, USART_FLAG_TXE) == RESET) {
            if (--to == 0) return;
        }
        USART_SendData(USART6, buf[i]);
    }
}

void uart6_send_str(const char *str)
{
    if (!str) return;
    uart6_send_buf((const uint8_t *)str, (uint16_t)strlen(str));
}

/* ------------------------------------------------------------------------
 * SymbIO Ring Buffer & Multi-Channel Dispatcher
 * ------------------------------------------------------------------------ */
void symbio_ring_init(void)
{
    memset((void *)&g_symbio_ring_impl, 0, sizeof(g_symbio_ring_impl));
    g_symbio_ring_impl.buf_size = SYMBIO_RING_DATA_SIZE;
    __asm volatile("fence" ::: "memory");
    g_symbio_ring_impl.magic = SYMBIO_RING_MAGIC;
}

static uint32_t ring_free_space(void)
{
    uint32_t head = g_symbio_ring_impl.head;
    uint32_t tail = g_symbio_ring_impl.tail;
    uint32_t used = (head >= tail) ? (head - tail)
                                   : (SYMBIO_RING_DATA_SIZE - tail + head);
    return (SYMBIO_RING_DATA_SIZE - 1u) - used;
}

static void ring_push(const uint8_t *data, uint16_t len)
{
    uint32_t head = g_symbio_ring_impl.head;
    for (uint16_t i = 0; i < len; i++) {
        g_symbio_ring_impl.data[head] = data[i];
        head = (head + 1u) % SYMBIO_RING_DATA_SIZE;
    }
    __asm volatile("fence" ::: "memory");
    g_symbio_ring_impl.head = head;
}

void symbio_ring_log(const char *msg, uint16_t msg_len)
{
    if (!msg || msg_len == 0) return;
    if (msg_len > SYMBIO_RING_MAX_MSG) msg_len = SYMBIO_RING_MAX_MSG;

    uint16_t pad_len   = (uint16_t)((msg_len + 3u) & ~3u);
    if (pad_len < 4)    pad_len = 4;
    uint16_t total_len = 12 + pad_len;

    uint8_t pkt[252];
    memset(pkt, 0, sizeof(pkt));

    uint32_t tick_ms = s_ms;
    /* TIMER: bit31-30=0b10 (Shell_ASCII), bit29-0=tick_ms */
    uint32_t timer = (0x02u << 30) | (tick_ms & 0x3FFFFFFFu);

    pkt[0]  = 0xAA;
    pkt[1]  = (uint8_t)total_len;
    pkt[2]  = s_sn++;
    pkt[3]  = 0;
    pkt[4]  = (uint8_t)(timer >> 24);
    pkt[5]  = (uint8_t)(timer >> 16);
    pkt[6]  = (uint8_t)(timer >>  8);
    pkt[7]  = (uint8_t)(timer);
    pkt[8]  = 0;
    pkt[9]  = 0;
    pkt[10] = 0;
    pkt[11] = (uint8_t)msg_len;
    memcpy(pkt + 12, msg, msg_len);

    uint8_t chk = 0;
    for (uint16_t i = 0; i < total_len; i++) {
        if (i != 3) chk ^= pkt[i];
    }
    pkt[3] = chk;

    /* 1. Push to SRAM ring buffer (for MAC-6c SWDIO read) */
    if (g_symbio_ring_impl.magic == SYMBIO_RING_MAGIC &&
        ring_free_space() >= (uint32_t)total_len + 4u) {
        ring_push(pkt, total_len);
    }

    /* 2. Send out through UART6 hardware port (for PC COM7) */
    uart6_send_buf(pkt, total_len);
}

void symbio_log(const char *fmt, ...)
{
    char buf[240];
    va_list ap;
    va_start(ap, fmt);
    int len = vsnprintf(buf, (int)sizeof(buf) - 1, fmt, ap);
    va_end(ap);
    if (len > 0) {
        if (len >= (int)sizeof(buf)) len = (int)sizeof(buf) - 1;
        symbio_ring_log(buf, (uint16_t)len);
    }
}
