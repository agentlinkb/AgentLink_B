// MachXO3L-6900 PicoRV32 RV32I SoC
// - 16 KB on-chip EBR (4096 x 32-bit, byte-enabled, 16 x DP8KC)
// - External SPI Flash (U6) Bootloader from offset 0x040000 (zero NVCM usage)
// - Runtime MMIO SPI Master (0xFFFF_0300) sharing U6 pins after boot
// - 115200 bps UART (0xFFFF_0100), GPIO LED/DIP (0xFFFF_0200), 32-bit Timer (0xFFFF_0400)

module soc_top (
    output wire [7:0] led,
    input  wire [3:0] dip_sw,
    output wire       uart_tx,
    input  wire       uart_rx,
    output wire       spi_cs_n,
    output wire       spi_sck,
    output wire       spi_mosi,
    input  wire       spi_miso
);

    // ----------------------------------------------------------------
    // Internal Oscillator: 26.60 MHz
    // UART 115200 bps => CLK_DIV = 26,600,000 / 115,200 = 230.9 -> 231 (-0.04% err)
    // ----------------------------------------------------------------
    wire clk;
    (* FREQUENCY_PIN_OSC="26.60" *)
    OSCH #(
        .NOM_FREQ("26.60")
    ) OSCH_inst (
        .STDBY(1'b0),
        .OSC(clk),
        .SEDSTDBY()
    );

    // Power-on reset generator (MachXO3L GSR initializes regs to 0)
    reg [7:0] por_cnt   = 8'd0;
    reg       por_rst_n = 1'b0;

    always @(posedge clk) begin
        if (por_cnt != 8'hFF) begin
            por_cnt   <= por_cnt + 8'd1;
            por_rst_n <= 1'b0;
        end else begin
            por_rst_n <= 1'b1;
        end
    end

    // Free-running 32-bit cycle counter (26.6 MHz)
    reg [31:0] cycle_cnt;
    always @(posedge clk or negedge por_rst_n) begin
        if (!por_rst_n)
            cycle_cnt <= 32'd0;
        else
            cycle_cnt <= cycle_cnt + 32'd1;
    end

    // ----------------------------------------------------------------
    // External SPI Flash Bootloader + Post-Boot MMIO SPI Master
    // ----------------------------------------------------------------
    wire        boot_bram_en;
    wire [11:0] boot_bram_addr;
    wire [3:0]  boot_bram_we;
    wire [31:0] boot_bram_wdata;
    wire        boot_done;
    wire        boot_blank;

    reg         spi_mmio_cs_n;
    reg         spi_mmio_start;
    reg  [7:0]  spi_mmio_tx;
    wire [7:0]  spi_mmio_rx;
    wire        spi_mmio_busy;

    soc_spi_boot #(
        .FLASH_OFFSET(24'h040000),
        .LAST_WORD   (12'hFFF)
    ) u_boot (
        .clk          (clk),
        .rst_n        (por_rst_n),
        .spi_cs_n     (spi_cs_n),
        .spi_sck      (spi_sck),
        .spi_mosi     (spi_mosi),
        .spi_miso     (spi_miso),
        .bram_en      (boot_bram_en),
        .bram_addr    (boot_bram_addr),
        .bram_we      (boot_bram_we),
        .bram_wdata   (boot_bram_wdata),
        .boot_done    (boot_done),
        .boot_blank   (boot_blank),
        .mmio_cs_n    (spi_mmio_cs_n),
        .mmio_start   (spi_mmio_start),
        .mmio_tx_byte (spi_mmio_tx),
        .mmio_rx_byte (spi_mmio_rx),
        .mmio_busy    (spi_mmio_busy)
    );

    // Release CPU reset once 16 KB firmware image is loaded and non-blank
    reg cpu_rst_n;
    always @(posedge clk or negedge por_rst_n) begin
        if (!por_rst_n)
            cpu_rst_n <= 1'b0;
        else
            cpu_rst_n <= boot_done && !boot_blank;
    end

    // ----------------------------------------------------------------
    // PicoRV32 RV32I Soft Core
    // ----------------------------------------------------------------
    wire        cpu_trap;
    wire        mem_valid;
    wire        mem_instr;
    reg         mem_ready;
    wire [31:0] mem_addr;
    wire [31:0] mem_wdata;
    wire [3:0]  mem_wstrb;
    wire [31:0] mem_rdata;

    picorv32 #(
        .PROGADDR_RESET    (32'h00000000),
        .STACKADDR         (32'h00004000),
        .ENABLE_COUNTERS   (1'b0),
        .ENABLE_COUNTERS64 (1'b0),
        .ENABLE_REGS_16_31 (1'b1),
        .ENABLE_REGS_DUALPORT(1'b1),
        .ENABLE_MUL        (1'b0),
        .ENABLE_DIV        (1'b0),
        .ENABLE_IRQ        (1'b0),
        .ENABLE_PCPI       (1'b0),
        .TWO_STAGE_SHIFT   (1'b1),
        .BARREL_SHIFTER    (1'b0),
        .CATCH_MISALIGN    (1'b1),
        .CATCH_ILLINSN     (1'b1),
        .LATCHED_MEM_RDATA (1'b0),
        .COMPRESSED_ISA    (1'b0)
    ) u_cpu (
        .clk       (clk),
        .resetn    (cpu_rst_n),
        .trap      (cpu_trap),
        .mem_valid (mem_valid),
        .mem_instr (mem_instr),
        .mem_ready (mem_ready),
        .mem_addr  (mem_addr),
        .mem_wdata (mem_wdata),
        .mem_wstrb (mem_wstrb),
        .mem_rdata (mem_rdata)
    );

    // ----------------------------------------------------------------
    // Address Decoding
    // ----------------------------------------------------------------
    wire bus_req   = mem_valid && !mem_ready;
    wire bram_sel  = (mem_addr[31:14] == 18'd0);          // 0x0000_0000 ~ 0x0000_3FFF (16 KB)
    wire uart_sel  = (mem_addr[31:8]  == 24'hFFFF01);     // 0xFFFF_0100
    wire gpio_sel  = (mem_addr[31:8]  == 24'hFFFF02);     // 0xFFFF_0200
    wire spi_sel   = (mem_addr[31:8]  == 24'hFFFF03);     // 0xFFFF_0300
    wire timer_sel = (mem_addr[31:8]  == 24'hFFFF04);     // 0xFFFF_0400

    // ----------------------------------------------------------------
    // 16 KB On-Chip EBR (Muxed between SPI Bootloader and CPU)
    // ----------------------------------------------------------------
    wire        bram_en_actual    = !boot_done ? boot_bram_en    : (bram_sel && bus_req);
    wire [11:0] bram_addr_actual  = !boot_done ? boot_bram_addr  : mem_addr[13:2];
    wire [3:0]  bram_we_actual    = !boot_done ? boot_bram_we    : (bram_sel ? mem_wstrb : 4'h0);
    wire [31:0] bram_wdata_actual = !boot_done ? boot_bram_wdata : mem_wdata;
    wire [31:0] bram_rdata;

    soc_bram u_bram (
        .clk   (clk),
        .en    (bram_en_actual),
        .addr  (bram_addr_actual),
        .we    (bram_we_actual),
        .wdata (bram_wdata_actual),
        .rdata (bram_rdata)
    );

    // ----------------------------------------------------------------
    // UART (115200 bps @ 26.60 MHz, CLK_DIV = 231)
    // ----------------------------------------------------------------
    reg        uart_tx_start;
    reg  [7:0] uart_tx_byte;
    wire       uart_tx_busy;
    wire [7:0] uart_rx_byte;
    wire       uart_rx_valid;

    reg  [7:0] uart_rx_buf;
    reg        uart_rx_flag;

    uart_tx #(.CLK_DIV(231)) u_tx (
        .clk      (clk),
        .rst      (!cpu_rst_n),
        .tx_data  (uart_tx_byte),
        .tx_start (uart_tx_start),
        .tx_busy  (uart_tx_busy),
        .tx       (uart_tx)
    );

    uart_rx #(.TICKS_PER_BIT(231)) u_rx (
        .clk      (clk),
        .rst      (!cpu_rst_n),
        .rx       (uart_rx),
        .rx_data  (uart_rx_byte),
        .rx_valid (uart_rx_valid)
    );

    // ----------------------------------------------------------------
    // Bus & Peripheral Register Logic (Exact 1-Cycle Synchronous Timing)
    // ----------------------------------------------------------------
    reg [7:0]  gpio_led;
    reg        bram_sel_r;
    reg [31:0] periph_rdata;

    wire uart_tx_busy_full = uart_tx_busy | uart_tx_start;
    wire spi_busy_full     = spi_mmio_busy | spi_mmio_start;

    always @(posedge clk or negedge cpu_rst_n) begin
        if (!cpu_rst_n) begin
            mem_ready      <= 1'b0;
            bram_sel_r     <= 1'b0;
            periph_rdata   <= 32'h0;
            gpio_led       <= 8'h00;
            uart_tx_start  <= 1'b0;
            uart_tx_byte   <= 8'h00;
            uart_rx_buf    <= 8'h00;
            uart_rx_flag   <= 1'b0;
            spi_mmio_cs_n  <= 1'b1;
            spi_mmio_start <= 1'b0;
            spi_mmio_tx    <= 8'h00;
        end else begin
            mem_ready      <= 1'b0;
            uart_tx_start  <= 1'b0;
            spi_mmio_start <= 1'b0;

            // Latch incoming UART RX byte
            if (uart_rx_valid) begin
                uart_rx_buf  <= uart_rx_byte;
                uart_rx_flag <= 1'b1;
            end

            if (bus_req) begin
                mem_ready  <= 1'b1;
                bram_sel_r <= bram_sel;

                if (uart_sel) begin
                    case (mem_addr[3:0])
                        4'h0: begin
                            if (|mem_wstrb) begin
                                if (!uart_tx_busy_full) begin
                                    uart_tx_byte  <= mem_wdata[7:0];
                                    uart_tx_start <= 1'b1;
                                end
                            end else begin
                                periph_rdata <= {24'h0, uart_rx_buf};
                                if (!uart_rx_valid)
                                    uart_rx_flag <= 1'b0;
                            end
                        end
                        4'h8: begin
                            periph_rdata <= {30'h0, uart_rx_flag, uart_tx_busy_full};
                        end
                        default: periph_rdata <= 32'h0;
                    endcase
                end else if (gpio_sel) begin
                    case (mem_addr[3:0])
                        4'h0: begin
                            if (|mem_wstrb)
                                gpio_led <= mem_wdata[7:0];
                            periph_rdata <= {24'h0, gpio_led};
                        end
                        4'h4: begin
                            periph_rdata <= {28'h0, dip_sw};
                        end
                        default: periph_rdata <= 32'h0;
                    endcase
                end else if (spi_sel) begin
                    case (mem_addr[3:0])
                        4'h0: begin
                            if (|mem_wstrb)
                                spi_mmio_cs_n <= mem_wdata[0];
                            periph_rdata <= {31'h0, spi_mmio_cs_n};
                        end
                        4'h4: begin
                            if (|mem_wstrb) begin
                                if (!spi_busy_full) begin
                                    spi_mmio_tx    <= mem_wdata[7:0];
                                    spi_mmio_start <= 1'b1;
                                end
                            end
                            periph_rdata <= {24'h0, spi_mmio_rx};
                        end
                        4'h8: begin
                            periph_rdata <= {30'h0, boot_done, spi_busy_full};
                        end
                        default: periph_rdata <= 32'h0;
                    endcase
                end else if (timer_sel) begin
                    periph_rdata <= cycle_cnt;
                end else begin
                    periph_rdata <= 32'h0;
                end
            end
        end
    end

    // Direct combinational mux aligns synchronous EBR output with mem_ready
    assign mem_rdata = bram_sel_r ? bram_rdata : periph_rdata;

    // LED status:
    //  - Booting from SPI Flash : 0x81
    //  - Flash 0x040000 blank   : alternating 0xAA / 0x55 (~1.6 Hz)
    //  - CPU trap               : alternating 0xF0 / 0x0F (~3.2 Hz)
    //  - Normal CPU run         : gpio_led
    assign led = !boot_done ? 8'h81 :
                 boot_blank ? (cycle_cnt[23] ? 8'hAA : 8'h55) :
                 cpu_trap   ? (cycle_cnt[22] ? 8'hF0 : 8'h0F) :
                              gpio_led;

endmodule
