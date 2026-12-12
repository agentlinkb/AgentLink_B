module uart_tx (
    input  wire       clk,
    input  wire       rst,
    input  wire [7:0] tx_data,
    input  wire       tx_start,
    output reg        tx_busy,
    output reg        tx
);

    parameter CLK_DIV = 19;  // ~2.2 MHz / 115200 baud

    reg [8:0]  baud_cnt;
    reg [3:0]  bit_cnt; // 0-8=data, 9=stop bit
    reg [7:0]  shift;
    reg        sending;

    always @(posedge clk) begin
        if (rst) begin
            tx      <= 1'b1;
            tx_busy <= 1'b0;
            sending <= 1'b0;
            baud_cnt <= 0;
            bit_cnt  <= 0;
        end else begin
            if (!sending) begin
                tx <= 1'b1;
                if (tx_start && !tx_busy) begin
                    sending <= 1'b1;
                    tx_busy <= 1'b1;
                    shift   <= tx_data;
                    baud_cnt <= 0;
                    bit_cnt  <= 0;
                    tx <= 1'b0;  // start bit
                end
            end else begin
                if (baud_cnt == CLK_DIV - 1) begin
                    baud_cnt <= 0;
                    if (bit_cnt < 8) begin
                        tx <= shift[0];
                        shift <= {1'b0, shift[7:1]};
                        bit_cnt <= bit_cnt + 1;
                    end else if (bit_cnt == 8) begin
                        tx <= 1'b1;  // stop bit (starts)
                        bit_cnt <= bit_cnt + 1;
                    end else begin
                        // bit_cnt == 9: stop bit done
                        sending <= 1'b0;
                        tx_busy <= 1'b0;
                    end
                end else begin
                    baud_cnt <= baud_cnt + 1;
                end
            end
        end
    end

endmodule
