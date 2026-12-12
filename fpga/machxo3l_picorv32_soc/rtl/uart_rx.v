module uart_rx (
    input  wire       clk,
    input  wire       rst,
    input  wire       rx,
    output reg  [7:0] rx_data,
    output reg        rx_valid
);

    parameter TICKS_PER_BIT = 19;  // ~2.2 MHz / 115200 baud

    reg [8:0]  cnt;
    reg [3:0]  bit_idx;
    reg [7:0]  shift;
    reg [1:0]  state;
    reg        rx_s0, rx_s1;

    localparam IDLE      = 0;
    localparam RECV      = 1;
    localparam STOP      = 2;

    // Synchronize async rx input
    always @(posedge clk) begin
        rx_s0 <= rx;
        rx_s1 <= rx_s0;
    end

    always @(posedge clk) begin
        if (rst) begin
            state    <= IDLE;
            rx_data  <= 8'h00;
            rx_valid <= 1'b0;
            cnt      <= 0;
            bit_idx  <= 0;
        end else begin
            rx_valid <= 1'b0;

            case (state)
                IDLE: begin
                    cnt     <= 0;
                    bit_idx <= 0;
                    // Detect falling edge = start bit
                    if (rx_s1 && !rx_s0) begin
                        state <= RECV;
                        cnt   <= TICKS_PER_BIT / 2 - 1;
                    end
                end

                RECV: begin
                    if (cnt == 0) begin
                        if (bit_idx == 0) begin
                            // Verify start bit still low at mid-point
                            if (!rx_s1) begin
                                bit_idx <= bit_idx + 1;
                            end else begin
                                state <= IDLE;  // false start
                            end
                        end else begin
                            // Sample data bit (LSB first)
                            shift <= {rx_s1, shift[7:1]};
                            if (bit_idx == 8) begin
                                state <= STOP;
                            end
                            bit_idx <= bit_idx + 1;
                        end
                        cnt <= TICKS_PER_BIT - 1;
                    end else begin
                        cnt <= cnt - 1;
                    end
                end

                STOP: begin
                    if (cnt == 0) begin
                        rx_data  <= shift;
                        rx_valid <= 1'b1;
                        state    <= IDLE;
                    end else begin
                        cnt <= cnt - 1;
                    end
                end
            endcase
        end
    end

endmodule
