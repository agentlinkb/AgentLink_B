# XCZU15EG (PZ-ZU15EG) 零侵入 PS SYSMON + LED1/LED2 (MIO72/MIO74) 控制脚本
# 用法: xsdb xczu15eg_ps_demo.tcl <action> [cycles] [delay_ms] [hw_server_url]
#   action: demo | telemetry | led_on | led_off | blink

set action   [expr {[llength $argv] > 0 ? [lindex $argv 0] : "demo"}]
set cycles   [expr {[llength $argv] > 1 ? [lindex $argv 1] : 4}]
set delay_ms [expr {[llength $argv] > 2 ? [lindex $argv 2] : 350}]
set url      [expr {[llength $argv] > 3 ? [lindex $argv 3] : "tcp:127.0.0.1:3121"}]

set GPIO_MASK_DATA_2_MSW 0xFF0A0014
set GPIO_DATA_2_RO       0xFF0A0068
set GPIO_DIRM_2          0xFF0A0284
set GPIO_OEN_2           0xFF0A0288

# Bank2 bit20 = MIO72 (LED1), bit22 = MIO74 (LED2); 在 MSW (高16位) 中对应 bit4 与 bit6
set LED_BANK2_BITS       0x00500000
set LED1_BIT_POS         20
set LED2_BIT_POS         22

proc mrd_u32 {addr} {
    set val [lindex [mrd -value $addr 1] 0]
    return [expr {$val & 0xFFFFFFFF}]
}

proc read_sysmon {} {
    set raw_temp [expr {[mrd_u32 0xFFA50800] & 0xFFFF}]
    set raw_sup1 [expr {[mrd_u32 0xFFA50804] & 0xFFFF}]
    set raw_sup2 [expr {[mrd_u32 0xFFA50808] & 0xFFFF}]
    set raw_sup3 [expr {[mrd_u32 0xFFA50818] & 0xFFFF}]

    # UG1085 ZynqMP PS SYSMON 官方换算公式 (内部基准)
    set temp_c [expr {$raw_temp * 509.3140064 / 65536.0 - 280.23087870}]
    set sup1_v [expr {$raw_sup1 * 3.0 / 65536.0}]
    set sup2_v [expr {$raw_sup2 * 3.0 / 65536.0}]
    set sup3_v [expr {$raw_sup3 * 3.0 / 65536.0}]

    puts [format "SYSMON: temp_c=%.2f raw_temp=0x%04X vcc_psintlp=%.3f vcc_psintfp=%.3f vcc_psaux=%.3f" \
        $temp_c $raw_temp $sup1_v $sup2_v $sup3_v]
}

proc ensure_led_gpio_output {} {
    global GPIO_DIRM_2 GPIO_OEN_2 LED_BANK2_BITS
    set dirm [mrd_u32 $GPIO_DIRM_2]
    set oen  [mrd_u32 $GPIO_OEN_2]
    if {($dirm & $LED_BANK2_BITS) != $LED_BANK2_BITS} {
        mwr $GPIO_DIRM_2 [expr {$dirm | $LED_BANK2_BITS}]
    }
    if {($oen & $LED_BANK2_BITS) != $LED_BANK2_BITS} {
        mwr $GPIO_OEN_2 [expr {$oen | $LED_BANK2_BITS}]
    }
}

# led1_on / led2_on: 1=点亮(低电平0), 0=熄灭(高电平1)
proc set_leds_and_verify {step_name led1_on led2_on} {
    global GPIO_MASK_DATA_2_MSW GPIO_DATA_2_RO LED1_BIT_POS LED2_BIT_POS
    set led1_pin [expr {$led1_on ? 0 : 1}]
    set led2_pin [expr {$led2_on ? 0 : 1}]

    # MASK_DATA_2_MSW: 高16位为写掩码(0=允许写入, 1=禁止修改), 仅解锁 bit4(MIO72) 与 bit6(MIO74) -> 0xFFAF
    set mask_hi 0xFFAF
    set data_lo [expr {(($led1_pin & 1) << 4) | (($led2_pin & 1) << 6)}]
    set wr_val  [expr {($mask_hi << 16) | $data_lo}]
    mwr $GPIO_MASK_DATA_2_MSW $wr_val

    set ro [mrd_u32 $GPIO_DATA_2_RO]
    set got1 [expr {($ro >> $LED1_BIT_POS) & 1}]
    set got2 [expr {($ro >> $LED2_BIT_POS) & 1}]
    set ok [expr {($got1 == $led1_pin) && ($got2 == $led2_pin)}]

    puts [format "LED_STATE: step=%s led1_on=%d led2_on=%d exp_mio72=%d exp_mio74=%d got_mio72=%d got_mio74=%d data_ro=0x%08X ok=%d" \
        $step_name $led1_on $led2_on $led1_pin $led2_pin $got1 $got2 $ro $ok]
    if {!$ok} {
        error "LED 回读校验失败: step=$step_name"
    }
}

connect -url $url
set psu_ready 0
for {set retry 0} {$retry < 24} {incr retry} {
    set found [targets -filter {name =~ "PSU"}]
    if {[string trim $found] ne ""} {
        set psu_ready 1
        break
    }
    after 250
}
if {!$psu_ready} {
    error "等待 PSU JTAG 目标超时 (6s)，请检查 MAC-09 PORT3 USBIP 挂载与开发板供电。可用 targets: [targets]"
}
targets -set -filter {name =~ "PSU"}

switch -- $action {
    "telemetry" {
        read_sysmon
    }
    "led_on" {
        ensure_led_gpio_output
        set_leds_and_verify "led_on" 1 1
    }
    "led_off" {
        ensure_led_gpio_output
        set_leds_and_verify "led_off" 0 0
    }
    "blink" {
        ensure_led_gpio_output
        for {set i 1} {$i <= $cycles} {incr i} {
            set_leds_and_verify "cycle_${i}_a" 1 0
            after $delay_ms
            set_leds_and_verify "cycle_${i}_b" 0 1
            after $delay_ms
        }
        set_leds_and_verify "final_on" 1 1
    }
    "demo" {
        read_sysmon
        ensure_led_gpio_output
        set_leds_and_verify "init_all_on" 1 1
        after $delay_ms
        set_leds_and_verify "init_all_off" 0 0
        after $delay_ms
        for {set i 1} {$i <= $cycles} {incr i} {
            set_leds_and_verify "blink_${i}_led1" 1 0
            after $delay_ms
            set_leds_and_verify "blink_${i}_led2" 0 1
            after $delay_ms
        }
        set_leds_and_verify "done_all_on" 1 1
    }
    default {
        error "未知 action: $action (支持: demo, telemetry, led_on, led_off, blink)"
    }
}

puts "=== AP_STATUS ==="
puts [targets -filter {name =~ "Cortex-A53*"}]
disconnect
exit
