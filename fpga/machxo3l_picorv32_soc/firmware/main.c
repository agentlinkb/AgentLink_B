#include <stdint.h>

/* MMIO Register Map (matches soc_rtl/soc_top.v) */
#define UART_DATA    (*(volatile uint32_t *)0xFFFF0100u)
#define UART_STATUS  (*(volatile uint32_t *)0xFFFF0108u)
#define UART_TX_BUSY (UART_STATUS & 0x1u)
#define UART_RX_RDY  (UART_STATUS & 0x2u)

#define GPIO_LED     (*(volatile uint32_t *)0xFFFF0200u)
#define GPIO_DIP     (*(volatile uint32_t *)0xFFFF0204u)

#define SPI_CS       (*(volatile uint32_t *)0xFFFF0300u)
#define SPI_DATA     (*(volatile uint32_t *)0xFFFF0304u)
#define SPI_STATUS   (*(volatile uint32_t *)0xFFFF0308u)
#define SPI_BUSY     (SPI_STATUS & 0x1u)

#define TIMER_CYCLES (*(volatile uint32_t *)0xFFFF0400u)
#define CPU_HZ       26600000u

static void uart_putc(char c) {
    while (UART_TX_BUSY) {}
    UART_DATA = (uint32_t)(uint8_t)c;
}

static void uart_puts(const char *s) {
    while (*s) {
        if (*s == '\n') uart_putc('\r');
        uart_putc(*s++);
    }
}

static void uart_put_hex8(uint8_t v) {
    static const char hex[] = "0123456789ABCDEF";
    uart_putc(hex[(v >> 4) & 0xFu]);
    uart_putc(hex[v & 0xFu]);
}

static void uart_put_hex32(uint32_t v) {
    uart_put_hex8((uint8_t)(v >> 24));
    uart_put_hex8((uint8_t)(v >> 16));
    uart_put_hex8((uint8_t)(v >> 8));
    uart_put_hex8((uint8_t)v);
}

static uint8_t spi_xfer(uint8_t tx) {
    while (SPI_BUSY) {}
    SPI_DATA = (uint32_t)tx;
    while (SPI_BUSY) {}
    return (uint8_t)(SPI_DATA & 0xFFu);
}

static void flash_read_jedec_id(uint8_t id[3]) {
    SPI_CS = 0u;
    (void)spi_xfer(0x9Fu);
    id[0] = spi_xfer(0x00u);
    id[1] = spi_xfer(0x00u);
    id[2] = spi_xfer(0x00u);
    SPI_CS = 1u;
}

static void flash_dump_bytes(uint32_t addr, uint32_t count) {
    SPI_CS = 0u;
    (void)spi_xfer(0x03u);
    (void)spi_xfer((uint8_t)(addr >> 16));
    (void)spi_xfer((uint8_t)(addr >> 8));
    (void)spi_xfer((uint8_t)(addr));
    for (uint32_t i = 0; i < count; i++) {
        uint8_t b = spi_xfer(0x00u);
        uart_put_hex8(b);
        uart_putc(' ');
    }
    SPI_CS = 1u;
    uart_putc('\n');
}

static void print_help(void) {
    uart_puts("Commands: [i]=Flash JEDEC ID  [r]=Dump 0x040000  [d]=DIP  [t]=Timer  [h]=Help\n");
}

static void print_jedec(void) {
    uint8_t id[3];
    flash_read_jedec_id(id);
    uart_puts("Ext SPI Flash JEDEC ID: 0x");
    uart_put_hex8(id[0]);
    uart_put_hex8(id[1]);
    uart_put_hex8(id[2]);
    uart_putc('\n');
}

int main(void) {
    GPIO_LED = 0x55u;

    uart_puts("\n====================================================\n");
    uart_puts("MachXO3L-6900 PicoRV32 RV32I SoC (OSS Yosys+NextPNR / Ext Flash)\n");
    uart_puts("RAM: 16KB EBR | OSCH: 26.60MHz | UART: 115200 8N1\n");
    uart_puts("====================================================\n");

    print_jedec();

    uart_puts("DIP_SW: 0x");
    uart_put_hex8((uint8_t)(GPIO_DIP & 0xFu));
    uart_puts("  Cycles: 0x");
    uart_put_hex32(TIMER_CYCLES);
    uart_putc('\n');

    print_help();
    uart_puts("> ");

    uint8_t led_mask = 0x01u;
    uint32_t last_tick = TIMER_CYCLES;
    const uint32_t step_cycles = CPU_HZ / 4u; /* 250 ms LED chase */

    while (1) {
        uint32_t now = TIMER_CYCLES;
        if ((uint32_t)(now - last_tick) >= step_cycles) {
            last_tick = now;
            GPIO_LED = led_mask;
            led_mask = (uint8_t)(led_mask << 1);
            if (led_mask == 0u) led_mask = 0x01u;
        }

        if (UART_RX_RDY) {
            char c = (char)(UART_DATA & 0xFFu);
            uart_putc(c);
            uart_putc('\n');
            if (c == 'i' || c == 'I') {
                print_jedec();
            } else if (c == 'r' || c == 'R') {
                uart_puts("Flash@0x040000: ");
                flash_dump_bytes(0x040000u, 16u);
            } else if (c == 'd' || c == 'D') {
                uart_puts("DIP_SW: 0x");
                uart_put_hex8((uint8_t)(GPIO_DIP & 0xFu));
                uart_putc('\n');
            } else if (c == 't' || c == 'T') {
                uart_puts("TIMER_CYCLES: 0x");
                uart_put_hex32(TIMER_CYCLES);
                uart_putc('\n');
            } else {
                print_help();
            }
            uart_puts("> ");
        }
    }
}
