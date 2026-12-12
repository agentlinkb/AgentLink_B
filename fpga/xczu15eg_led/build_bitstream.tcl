# Vivado 2021.1 Non-Project Mode 批处理综合与比特流生成脚本
# 用法: vivado -mode batch -source build_bitstream.tcl -tclargs <src_dir> <out_dir>

if {$argc < 2} {
    error "用法: build_bitstream.tcl <src_dir> <out_dir>"
}

set src_dir [file normalize [lindex $argv 0]]
set out_dir [file normalize [lindex $argv 1]]
file mkdir $out_dir

set part "xczu15eg-ffvb1156-2-i"
set top  "xczu15eg_led"

set_part $part
read_verilog [file join $src_dir "xczu15eg_led.v"]
read_xdc     [file join $src_dir "xczu15eg_led.xdc"]

synth_design -top $top -part $part
opt_design
place_design
route_design

report_timing_summary -file [file join $out_dir "timing_summary.rpt"]
report_utilization    -file [file join $out_dir "utilization.rpt"]
write_bitstream -force [file join $out_dir "${top}.bit"]

puts "=== VIVADO BUILD COMPLETE: [file join $out_dir ${top}.bit] ==="
