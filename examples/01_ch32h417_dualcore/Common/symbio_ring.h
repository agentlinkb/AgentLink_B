/*******************************************************************************
 * symbio_ring.h - MA-74 SymbIO ring buffer & UART6 LOG/DIAG output
 * MAC-6c reads ring via SWD, and PC reads COM7 (UART6)
 *
 * Frame format: SymbIO Shell ASCII (type=10)
 *   0xAA | len | sn | chk | TIMER[4B] | FMT32[4B] | ASCII[4B-aligned]
 *******************************************************************************/
#ifndef __SYMBIO_RING_H__
#define __SYMBIO_RING_H__

#include <stdint.h>

#define SYMBIO_RING_MAGIC      0x53594D42U   /* 'SYMB' */
#define SYMBIO_RING_BASE_ADDR  0x200E0000U   /* DTCM SRAM start */
#define SYMBIO_RING_DATA_SIZE  2048          /* ring data bytes */
#define SYMBIO_RING_MAX_MSG    236           /* max single log string */

typedef struct {
    volatile uint32_t magic;                       /* 0x53594D42 when valid */
    volatile uint32_t head;                        /* write index into data[] */
    volatile uint32_t tail;                        /* read index (updated by MAC-6c) */
    volatile uint32_t buf_size;                    /* = SYMBIO_RING_DATA_SIZE */
    volatile uint8_t  data[SYMBIO_RING_DATA_SIZE]; /* frame data */
} __attribute__((packed)) symbio_ring_t;

/* Initialize ring buffer */
void     symbio_ring_init(void);

/* Write one ASCII log as a SymbIO Shell ASCII frame */
void     symbio_ring_log(const char *msg, uint16_t msg_len);

/* printf-style log wrapper */
void     symbio_log(const char *fmt, ...);

/* Set/Get millisecond timestamp */
void     symbio_set_ms(uint32_t ms);
uint32_t symbio_get_ms(void);

/* UART6 hardware output (PC10=TX, PC11=RX -> PC COM7) */
void     uart6_init(uint32_t baudrate);
void     uart6_send_buf(const uint8_t *buf, uint16_t len);
void     uart6_send_str(const char *str);

/* Pointer to control block */
extern symbio_ring_t * const g_symbio_ring_ptr;

/* Convenience macro */
#define MA74_LOG(fmt, ...)  symbio_log("[MA74] " fmt, ##__VA_ARGS__)

#endif /* __SYMBIO_RING_H__ */
