module netlink_debug (
    // NETLINK 接口
    input  wire       uart_rx,   // 接 NETLINK U1TX (E6)
    output wire       uart_tx,   // 接 NETLINK U1RX (C5)
    input  wire       u1_cs,     // 接 NETLINK U1CS (B9)
    input  wire       u1_rs,     // 接 NETLINK U1RS (F7)
    input  wire       gpio_in,   // 接 NETLINK GPIO (C4)
    input  wire       i2c_scl,   // 接 NETLINK SCL3 (D9)
    inout  wire       i2c_sda,   // 接 NETLINK SDA3 (A10)

    // 板载 8 颗 LED (Active Low, 0=亮, 1=灭)
    output wire [7:0] led
);

    // ==========================================
    // 1. 内部 12.09MHz 振荡器 OSCH
    // ==========================================
    wire clk;
    (* FREQUENCY_PIN_OSC="12.09" *)
    OSCH #(
        .NOM_FREQ("12.09")
    ) osc_inst (
        .STDBY(1'b0),
        .OSC(clk),
        .SEDSTDBY()
    );

    // I2C 端口保持高阻开漏状态
    assign i2c_sda = 1'bz;

    // ==========================================
    // 2. UART 115200 波特率分频与收发引擎
    // 12.09 MHz / 115200 ≈ 105
    // ==========================================
    localparam CLKS_PER_BIT = 105;

    // --- RX 模块 ---
    reg [2:0] rx_sync = 3'b111;
    always @(posedge clk) rx_sync <= {rx_sync[1:0], uart_rx};
    wire rx_bit = rx_sync[2];

    reg [2:0]  rx_state = 3'd0;
    reg [7:0]  rx_clk_cnt = 8'd0;
    reg [2:0]  rx_bit_idx = 3'd0;
    reg [7:0]  rx_data_reg = 8'd0;
    reg        rx_valid = 1'b0;
    reg [7:0]  rx_data = 8'd0;
    reg        rx_led_toggle = 1'b0;

    localparam RX_IDLE  = 3'd0;
    localparam RX_START = 3'd1;
    localparam RX_DATA  = 3'd2;
    localparam RX_STOP  = 3'd3;

    always @(posedge clk) begin
        rx_valid <= 1'b0;
        case (rx_state)
            RX_IDLE: begin
                rx_clk_cnt <= 8'd0;
                rx_bit_idx <= 3'd0;
                if (!rx_bit) begin
                    rx_state <= RX_START;
                end
            end

            RX_START: begin
                if (rx_clk_cnt == (CLKS_PER_BIT / 2)) begin
                    if (!rx_bit) begin
                        rx_clk_cnt <= 8'd0;
                        rx_state <= RX_DATA;
                    end else begin
                        rx_state <= RX_IDLE;
                    end
                end else begin
                    rx_clk_cnt <= rx_clk_cnt + 1'b1;
                end
            end

            RX_DATA: begin
                if (rx_clk_cnt == (CLKS_PER_BIT - 1)) begin
                    rx_clk_cnt <= 8'd0;
                    rx_data_reg[rx_bit_idx] <= rx_bit;
                    if (rx_bit_idx == 3'd7) begin
                        rx_state <= RX_STOP;
                    end else begin
                        rx_bit_idx <= rx_bit_idx + 1'b1;
                    end
                end else begin
                    rx_clk_cnt <= rx_clk_cnt + 1'b1;
                end
            end

            RX_STOP: begin
                if (rx_clk_cnt == (CLKS_PER_BIT - 1)) begin
                    rx_state <= RX_IDLE;
                    rx_valid <= 1'b1;
                    rx_data  <= rx_data_reg;
                    rx_led_toggle <= ~rx_led_toggle;
                end else begin
                    rx_clk_cnt <= rx_clk_cnt + 1'b1;
                end
            end

            default: rx_state <= RX_IDLE;
        endcase
    end

    // --- 周期性主动发送 "FPGA_OK\n" (每隔 0.5s 发送一次) ---
    reg [23:0] timer_500ms = 24'd0;
    reg        send_trigger = 1'b0;
    reg [3:0]  send_idx = 4'd0;
    reg [7:0]  auto_tx_byte = 8'd0;
    reg        auto_tx_req = 1'b0;

    always @(posedge clk) begin
        auto_tx_req <= 1'b0;
        if (timer_500ms >= 24'd6045000) begin // 0.5s @ 12.09MHz
            timer_500ms <= 24'd0;
            send_trigger <= 1'b1;
            send_idx <= 4'd0;
        end else begin
            timer_500ms <= timer_500ms + 1'b1;
        end

        // 状态机依次压入 "FPGA\n" (5 字节)
        if (send_trigger && !fifo_full) begin
            case (send_idx)
                4'd0: auto_tx_byte <= "F";
                4'd1: auto_tx_byte <= "P";
                4'd2: auto_tx_byte <= "G";
                4'd3: auto_tx_byte <= "A";
                4'd4: auto_tx_byte <= "\n";
                default: auto_tx_byte <= 8'd0;
            endcase
            auto_tx_req <= 1'b1;
            if (send_idx == 4'd4) begin
                send_trigger <= 1'b0;
            end else begin
                send_idx <= send_idx + 1'b1;
            end
        end
    end

    // --- 32 字节 FIFO 缓冲 ---
    reg [7:0] fifo_mem [0:31];
    reg [4:0] fifo_wr_ptr = 5'd0;
    reg [4:0] fifo_rd_ptr = 5'd0;
    wire      fifo_empty = (fifo_wr_ptr == fifo_rd_ptr);
    wire      fifo_full  = ((fifo_wr_ptr + 1'b1) == fifo_rd_ptr);

    // --- TX 模块 ---
    reg        tx_reg = 1'b1;
    reg [2:0]  tx_state = 3'd0;
    reg [7:0]  tx_clk_cnt = 8'd0;
    reg [2:0]  tx_bit_idx = 3'd0;
    reg [7:0]  tx_shift_reg = 8'd0;

    localparam TX_IDLE  = 3'd0;
    localparam TX_START = 3'd1;
    localparam TX_DATA  = 3'd2;
    localparam TX_STOP  = 3'd3;

    assign uart_tx = tx_reg;

    always @(posedge clk) begin
        // FIFO 写入 (回显数据 或 周期自发数据)
        if (rx_valid && !fifo_full) begin
            fifo_mem[fifo_wr_ptr] <= rx_data;
            fifo_wr_ptr <= fifo_wr_ptr + 1'b1;
        end else if (auto_tx_req && !fifo_full) begin
            fifo_mem[fifo_wr_ptr] <= auto_tx_byte;
            fifo_wr_ptr <= fifo_wr_ptr + 1'b1;
        end

        // TX 发送状态机
        case (tx_state)
            TX_IDLE: begin
                tx_reg <= 1'b1;
                tx_clk_cnt <= 8'd0;
                tx_bit_idx <= 3'd0;
                if (!fifo_empty) begin
                    tx_shift_reg <= fifo_mem[fifo_rd_ptr];
                    fifo_rd_ptr  <= fifo_rd_ptr + 1'b1;
                    tx_state     <= TX_START;
                end
            end

            TX_START: begin
                tx_reg <= 1'b0;
                if (tx_clk_cnt == (CLKS_PER_BIT - 1)) begin
                    tx_clk_cnt <= 8'd0;
                    tx_state <= TX_DATA;
                end else begin
                    tx_clk_cnt <= tx_clk_cnt + 1'b1;
                end
            end

            TX_DATA: begin
                tx_reg <= tx_shift_reg[tx_bit_idx];
                if (tx_clk_cnt == (CLKS_PER_BIT - 1)) begin
                    tx_clk_cnt <= 8'd0;
                    if (tx_bit_idx == 3'd7) begin
                        tx_state <= TX_STOP;
                    end else begin
                        tx_bit_idx <= tx_bit_idx + 1'b1;
                    end
                end else begin
                    tx_clk_cnt <= tx_clk_cnt + 1'b1;
                end
            end

            TX_STOP: begin
                tx_reg <= 1'b1;
                if (tx_clk_cnt == (CLKS_PER_BIT - 1)) begin
                    tx_state <= TX_IDLE;
                end else begin
                    tx_clk_cnt <= tx_clk_cnt + 1'b1;
                end
            end

            default: tx_state <= TX_IDLE;
        endcase
    end

    // ==========================================
    // 3. 心跳流水灯生成 (LED 4..7)
    // ==========================================
    reg [22:0] heartbeat_cnt = 23'd0;
    reg [1:0]  hb_pos = 2'd0;
    always @(posedge clk) begin
        if (heartbeat_cnt >= 23'd3022500) begin
            heartbeat_cnt <= 23'd0;
            hb_pos <= hb_pos + 1'b1;
        end else begin
            heartbeat_cnt <= heartbeat_cnt + 1'b1;
        end
    end

    wire [3:0] hb_led = ~(4'b0001 << hb_pos);

    // ==========================================
    // 4. 板载 LED 信号映射 (Active Low: 低电平点亮)
    // ==========================================
    // LED0 (H11): 直通显示 uart_rx (E6 / 接 NETLINK U1TX)
    // LED1 (J13): 直通显示 u1_cs   (B9 / 接 NETLINK U1CS)
    // LED2 (J11): 直通显示 u1_rs   (F7 / 接 NETLINK U1RS)
    // LED3 (L12): 直通显示 gpio_in (C4 / 接 NETLINK GPIO)
    // LED4~7: 心跳流水灯 (证明 FPGA 逻辑在持续运行)
    assign led[0] = uart_rx;
    assign led[1] = u1_cs;
    assign led[2] = u1_rs;
    assign led[3] = gpio_in;
    assign led[7:4] = hb_led;

endmodule
