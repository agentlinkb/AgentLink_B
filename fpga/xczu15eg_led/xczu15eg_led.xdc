set_property BITSTREAM.GENERAL.COMPRESS TRUE [current_design]
set_property BITSTREAM.CONFIG.USERID 32'hA515E601 [current_design]

create_clock -period 5.000 -name sys_clk [get_ports sys_clk_p]

set_property -dict {PACKAGE_PIN AE5  IOSTANDARD DIFF_SSTL12} [get_ports sys_clk_p]
set_property -dict {PACKAGE_PIN AH14 IOSTANDARD LVCMOS33}    [get_ports sys_rstn]

set_property -dict {PACKAGE_PIN F10  IOSTANDARD LVCMOS33}    [get_ports {led[0]}]
set_property -dict {PACKAGE_PIN E10  IOSTANDARD LVCMOS33}    [get_ports {led[1]}]
