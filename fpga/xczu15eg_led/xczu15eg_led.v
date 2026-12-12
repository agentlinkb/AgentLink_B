`timescale 1ns / 1ps
////////////////////////////////////////////////////////////////////////////////
// XCZU15EG (PZ-ZU15EG) PL 双路互补 PWM 呼吸灯示例
// - 输入差分时钟: sys_clk_p / sys_clk_n (AE5, 200MHz DIFF_SSTL12)
// - 输入低有效复位: sys_rstn (AH14, LVCMOS33)
// - 输出指示灯: led[0] (F10 -> LED3), led[1] (E10 -> LED4), 高电平点亮
////////////////////////////////////////////////////////////////////////////////
module xczu15eg_led #(
    parameter integer PWM_PERIOD_TICKS = 200000,  // 200MHz / 200000 = 1kHz PWM 载波
    parameter integer BREATH_STEP      = 200      // 约 1000 步完成单向渐变 (~1s 渐亮 + ~1s 渐暗)
)(
    input  wire       sys_clk_p,
    input  wire       sys_clk_n,
    input  wire       sys_rstn,
    output wire [1:0] led
);

    wire clk_ibuf;
    wire clk;

    IBUFDS #(
        .DIFF_TERM("FALSE"),
        .IBUF_LOW_PWR("TRUE"),
        .IOSTANDARD("DEFAULT")
    ) u_ibufds_sysclk (
        .O (clk_ibuf),
        .I (sys_clk_p),
        .IB(sys_clk_n)
    );

    BUFG u_bufg_sysclk (
        .I(clk_ibuf),
        .O(clk)
    );

    // 两级同步释放复位
    reg [1:0] rst_sync_r = 2'b00;
    always @(posedge clk or negedge sys_rstn) begin
        if (!sys_rstn)
            rst_sync_r <= 2'b00;
        else
            rst_sync_r <= {rst_sync_r[0], 1'b1};
    end
    wire rst_n = rst_sync_r[1];

    // PWM 载波计数器
    reg [17:0] pwm_cnt = 18'd0;
    wire pwm_tick = (pwm_cnt == PWM_PERIOD_TICKS - 1);

    always @(posedge clk) begin
        if (!rst_n)
            pwm_cnt <= 18'd0;
        else if (pwm_tick)
            pwm_cnt <= 18'd0;
        else
            pwm_cnt <= pwm_cnt + 18'd1;
    end

    // 呼吸占空比三角波调制
    reg [17:0] duty_cnt = 18'd0;
    reg        dir_down = 1'b0;

    always @(posedge clk) begin
        if (!rst_n) begin
            duty_cnt <= 18'd0;
            dir_down <= 1'b0;
        end else if (pwm_tick) begin
            if (!dir_down) begin
                if (duty_cnt + BREATH_STEP >= PWM_PERIOD_TICKS) begin
                    duty_cnt <= PWM_PERIOD_TICKS[17:0];
                    dir_down <= 1'b1;
                end else begin
                    duty_cnt <= duty_cnt + BREATH_STEP[17:0];
                end
            end else begin
                if (duty_cnt <= BREATH_STEP) begin
                    duty_cnt <= 18'd0;
                    dir_down <= 1'b0;
                end else begin
                    duty_cnt <= duty_cnt - BREATH_STEP[17:0];
                end
            end
        end
    end

    // 双路互补亮度输出: LED3(led[0]) 与 LED4(led[1]) 交替呼吸闪烁
    reg led0_r = 1'b0;
    reg led1_r = 1'b1;

    always @(posedge clk) begin
        if (!rst_n) begin
            led0_r <= 1'b0;
            led1_r <= 1'b1;
        end else begin
            led0_r <= (pwm_cnt < duty_cnt);
            led1_r <= (pwm_cnt >= duty_cnt);
        end
    end

    assign led = {led1_r, led0_r};

endmodule
