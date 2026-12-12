module top (
    output [7:0] led
);
    wire clk;

    // Lattice MachXO3 内部高频振荡器 OSCH
    (* FREQUENCY_PIN_OSC="12.09" *)
    OSCH #(
        .NOM_FREQ("12.09")
    ) osc_inst (
        .STDBY(1'b0),
        .OSC(clk),
        .SEDSTDBY()
    );

    // 12.09 MHz 时钟，分频至 ~5Hz (约 0.2 秒移动一次跑马灯)
    reg [23:0] cnt = 24'd0;
    reg [2:0]  pos = 3'd0;

    always @(posedge clk) begin
        if (cnt >= 24'd2418000) begin
            cnt <= 24'd0;
            pos <= pos + 1'b1;
        end else begin
            cnt <= cnt + 1'b1;
        end
    end

    // 共阳极（Active Low）：低电平点亮，单灯跑马灯效果
    assign led = ~(8'b00000001 << pos);

endmodule
