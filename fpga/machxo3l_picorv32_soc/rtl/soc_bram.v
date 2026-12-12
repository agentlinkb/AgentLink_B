// 16 KB (4096 x 32-bit) Synchronous Single-Port RAM with Byte Write Enables
// Split into 4 independent 4096x8 arrays so Lattice LSE / Synplify cleanly
// infers 16 x DP8KC EBR blocks (4 per byte lane) instead of PFU registers.

module soc_bram (
    input  wire        clk,
    input  wire        en,
    input  wire [11:0] addr,
    input  wire [3:0]  we,
    input  wire [31:0] wdata,
    output wire [31:0] rdata
);

    (* syn_ramstyle = "block_ram" *) reg [7:0] mem0 [0:4095];
    (* syn_ramstyle = "block_ram" *) reg [7:0] mem1 [0:4095];
    (* syn_ramstyle = "block_ram" *) reg [7:0] mem2 [0:4095];
    (* syn_ramstyle = "block_ram" *) reg [7:0] mem3 [0:4095];

    reg [7:0] rdata0;
    reg [7:0] rdata1;
    reg [7:0] rdata2;
    reg [7:0] rdata3;

    always @(posedge clk) begin
        if (en) begin
            if (we[0]) mem0[addr] <= wdata[7:0];
            rdata0 <= mem0[addr];
        end
    end

    always @(posedge clk) begin
        if (en) begin
            if (we[1]) mem1[addr] <= wdata[15:8];
            rdata1 <= mem1[addr];
        end
    end

    always @(posedge clk) begin
        if (en) begin
            if (we[2]) mem2[addr] <= wdata[23:16];
            rdata2 <= mem2[addr];
        end
    end

    always @(posedge clk) begin
        if (en) begin
            if (we[3]) mem3[addr] <= wdata[31:24];
            rdata3 <= mem3[addr];
        end
    end

    assign rdata = {rdata3, rdata2, rdata1, rdata0};

endmodule
