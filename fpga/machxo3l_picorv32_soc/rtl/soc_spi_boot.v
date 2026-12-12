// External SPI Flash Bootloader + Post-Boot MMIO SPI Master (Mode 0)
// Copies 16 KB (4096 words) from external SPI Flash offset 0x040000 into
// on-chip 16 KB EBR after FPGA DONE, then hands SPI bus control to PicoRV32.
// Never uses MachXO3L NVCM.

module soc_spi_boot #(
    parameter [23:0] FLASH_OFFSET = 24'h040000,
    parameter [11:0] LAST_WORD    = 12'hFFF   // 4096 words = 16 KB
) (
    input  wire        clk,
    input  wire        rst_n,

    // External SPI Flash pins (MachXO3L-6900 Starter Kit U6)
    output reg         spi_cs_n,
    output reg         spi_sck,
    output reg         spi_mosi,
    input  wire        spi_miso,

    // BRAM write interface (active while !boot_done)
    output reg         bram_en,
    output reg  [11:0] bram_addr,
    output reg  [3:0]  bram_we,
    output reg  [31:0] bram_wdata,

    // Boot status
    output reg         boot_done,
    output reg         boot_blank,

    // Runtime MMIO SPI Master interface (active once boot_done == 1)
    input  wire        mmio_cs_n,
    input  wire        mmio_start,
    input  wire [7:0]  mmio_tx_byte,
    output wire [7:0]  mmio_rx_byte,
    output wire        mmio_busy
);

    // ----------------------------------------------------------------
    // Shared SPI Mode 0 Byte Shifter (SCK = clk / 4 = 6.65 MHz @ 26.6 MHz)
    // ----------------------------------------------------------------
    reg        xfer_req;
    reg  [7:0] xfer_tx;
    reg        xfer_busy;
    reg        xfer_done;
    reg  [7:0] rx_byte;

    reg  [1:0] clk_div;
    reg        sck_phase;   // 0: drive rising edge & sample MISO, 1: drive falling edge & shift MOSI
    reg  [2:0] bit_cnt;
    reg  [7:0] tx_shift;
    reg  [7:0] rx_shift;

    assign mmio_rx_byte = rx_byte;
    assign mmio_busy    = xfer_busy | xfer_req;

    wire start_shifter = boot_done ? (mmio_start && !xfer_busy) : (xfer_req && !xfer_busy);
    wire [7:0] start_data = boot_done ? mmio_tx_byte : xfer_tx;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            spi_sck   <= 1'b0;
            spi_mosi  <= 1'b0;
            xfer_busy <= 1'b0;
            xfer_done <= 1'b0;
            rx_byte   <= 8'h00;
            clk_div   <= 2'd0;
            sck_phase <= 1'b0;
            bit_cnt   <= 3'd0;
            tx_shift  <= 8'h00;
            rx_shift  <= 8'h00;
        end else begin
            xfer_done <= 1'b0;

            if (!xfer_busy) begin
                spi_sck <= 1'b0;
                if (start_shifter) begin
                    xfer_busy <= 1'b1;
                    clk_div   <= 2'd0;
                    sck_phase <= 1'b0;
                    bit_cnt   <= 3'd7;
                    spi_mosi  <= start_data[7];
                    tx_shift  <= start_data;
                    rx_shift  <= 8'h00;
                end
            end else begin
                if (clk_div == 2'd1) begin
                    clk_div <= 2'd0;
                    if (!sck_phase) begin
                        // Rising edge: sample MISO
                        spi_sck   <= 1'b1;
                        rx_shift  <= {rx_shift[6:0], spi_miso};
                        sck_phase <= 1'b1;
                    end else begin
                        // Falling edge: advance bit
                        spi_sck   <= 1'b0;
                        sck_phase <= 1'b0;
                        if (bit_cnt == 3'd0) begin
                            xfer_busy <= 1'b0;
                            xfer_done <= 1'b1;
                            rx_byte   <= rx_shift;
                        end else begin
                            bit_cnt  <= bit_cnt - 3'd1;
                            spi_mosi <= tx_shift[6];
                            tx_shift <= {tx_shift[6:0], 1'b0};
                        end
                    end
                end else begin
                    clk_div <= clk_div + 2'd1;
                end
            end
        end
    end

    // ----------------------------------------------------------------
    // Bootloader FSM
    // ----------------------------------------------------------------
    localparam [3:0]
        ST_POR_WAIT   = 4'd0,
        ST_WAKE_START = 4'd1,
        ST_WAKE_WAIT  = 4'd2,
        ST_WAKE_DELAY = 4'd3,
        ST_CMD_START  = 4'd4,
        ST_CMD_WAIT   = 4'd5,
        ST_DATA_START = 4'd6,
        ST_DATA_WAIT  = 4'd7,
        ST_FINISH     = 4'd8,
        ST_DONE       = 4'd9;

    reg [3:0]  state;
    reg [15:0] wait_cnt;
    reg [1:0]  cmd_idx;
    reg [1:0]  byte_idx;
    reg [11:0] word_addr;
    reg [23:0] word_buf;

    wire [31:0] full_word = {rx_byte, word_buf};

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            state      <= ST_POR_WAIT;
            wait_cnt   <= 16'd0;
            spi_cs_n   <= 1'b1;
            xfer_req   <= 1'b0;
            xfer_tx    <= 8'h00;
            cmd_idx    <= 2'd0;
            byte_idx   <= 2'd0;
            word_addr  <= 12'd0;
            word_buf   <= 24'h0;
            bram_en    <= 1'b0;
            bram_addr  <= 12'd0;
            bram_we    <= 4'h0;
            bram_wdata <= 32'h0;
            boot_done  <= 1'b0;
            boot_blank <= 1'b0;
        end else begin
            xfer_req <= 1'b0;
            bram_en  <= 1'b0;
            bram_we  <= 4'h0;

            case (state)
                // Wait ~2.46 ms after FPGA DONE before touching SPI Flash
                ST_POR_WAIT: begin
                    spi_cs_n <= 1'b1;
                    if (wait_cnt == 16'hFFFF) begin
                        wait_cnt <= 16'd0;
                        spi_cs_n <= 1'b0;
                        state    <= ST_WAKE_START;
                    end else begin
                        wait_cnt <= wait_cnt + 16'd1;
                    end
                end

                // Send 0xAB (Release from Deep Power-Down)
                ST_WAKE_START: begin
                    xfer_tx  <= 8'hAB;
                    xfer_req <= 1'b1;
                    state    <= ST_WAKE_WAIT;
                end

                ST_WAKE_WAIT: begin
                    if (xfer_done) begin
                        spi_cs_n <= 1'b1;
                        wait_cnt <= 16'd0;
                        state    <= ST_WAKE_DELAY;
                    end
                end

                // Wait ~38 us (tRES1) after 0xAB
                ST_WAKE_DELAY: begin
                    spi_cs_n <= 1'b1;
                    if (wait_cnt == 16'd1023) begin
                        wait_cnt <= 16'd0;
                        spi_cs_n <= 1'b0;
                        cmd_idx  <= 2'd0;
                        state    <= ST_CMD_START;
                    end else begin
                        wait_cnt <= wait_cnt + 16'd1;
                    end
                end

                // Send 0x03 + 24-bit FLASH_OFFSET (0x040000)
                ST_CMD_START: begin
                    case (cmd_idx)
                        2'd0: xfer_tx <= 8'h03;
                        2'd1: xfer_tx <= FLASH_OFFSET[23:16];
                        2'd2: xfer_tx <= FLASH_OFFSET[15:8];
                        2'd3: xfer_tx <= FLASH_OFFSET[7:0];
                    endcase
                    xfer_req <= 1'b1;
                    state    <= ST_CMD_WAIT;
                end

                ST_CMD_WAIT: begin
                    if (xfer_done) begin
                        if (cmd_idx == 2'd3) begin
                            word_addr <= 12'd0;
                            byte_idx  <= 2'd0;
                            state     <= ST_DATA_START;
                        end else begin
                            cmd_idx <= cmd_idx + 2'd1;
                            state   <= ST_CMD_START;
                        end
                    end
                end

                // Stream 16 KB from external SPI Flash into on-chip EBR
                ST_DATA_START: begin
                    xfer_tx  <= 8'h00;
                    xfer_req <= 1'b1;
                    state    <= ST_DATA_WAIT;
                end

                ST_DATA_WAIT: begin
                    if (xfer_done) begin
                        case (byte_idx)
                            2'd0: begin
                                word_buf[7:0] <= rx_byte;
                                byte_idx      <= 2'd1;
                                state         <= ST_DATA_START;
                            end
                            2'd1: begin
                                word_buf[15:8] <= rx_byte;
                                byte_idx       <= 2'd2;
                                state          <= ST_DATA_START;
                            end
                            2'd2: begin
                                word_buf[23:16] <= rx_byte;
                                byte_idx        <= 2'd3;
                                state           <= ST_DATA_START;
                            end
                            2'd3: begin
                                bram_en    <= 1'b1;
                                bram_we    <= 4'hF;
                                bram_addr  <= word_addr;
                                bram_wdata <= full_word;

                                if (word_addr == 12'd0 &&
                                    (full_word == 32'hFFFFFFFF || full_word == 32'h00000000)) begin
                                    boot_blank <= 1'b1;
                                end

                                if (word_addr == LAST_WORD) begin
                                    spi_cs_n  <= 1'b1;
                                    state     <= ST_FINISH;
                                end else begin
                                    word_addr <= word_addr + 12'd1;
                                    byte_idx  <= 2'd0;
                                    state     <= ST_DATA_START;
                                end
                            end
                        endcase
                    end
                end

                // Allow final BRAM write pulse to commit before releasing bus
                ST_FINISH: begin
                    spi_cs_n  <= 1'b1;
                    boot_done <= 1'b1;
                    state     <= ST_DONE;
                end

                // Boot complete: pass CS_N through from CPU MMIO register
                ST_DONE: begin
                    boot_done <= 1'b1;
                    spi_cs_n  <= mmio_cs_n;
                end

                default: state <= ST_POR_WAIT;
            endcase
        end
    end

endmodule
