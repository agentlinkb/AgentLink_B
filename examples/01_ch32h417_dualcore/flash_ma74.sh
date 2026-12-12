#!/bin/bash
# flash_ma74.sh - 通过 WCH OpenOCD 烧录 MA-74 双核固件
# 用法: ./flash_ma74.sh [merged.bin|v5f.elf|v3f.elf]
# 说明: 需要 WCH-Link 物理连接到 MA-74 SWD 引脚

SCRIPT_DIR=""
OPENOCD="/mnt/wsl/PHYSICALDRIVE0p2/code/AgentLink_B/tools/toolchain/OpenOCD/OpenOCD/bin/openocd"
OPENOCD_CFG="/mnt/wsl/PHYSICALDRIVE0p2/code/AgentLink_B/tools/toolchain/OpenOCD/OpenOCD/bin/wch-dual-core.cfg"

V5F_ELF="/V5F/ch32h417_v5f.elf"
V3F_ELF="/V3F/ch32h417_v3f.elf"

if [ ! -f "" ] || [ ! -f "" ]; then
    echo "[ERROR] ELF files not found. Run 'make' first."
    exit 1
fi

echo "[FLASH] Flashing MA-74 dual-core via WCH OpenOCD..."
echo "  V5F: "
echo "  V3F: "

""     -f ""     -c "chip_id CH32H417"     -c "init"     -c "targets wch_riscv.cpu.0"     -c "halt"     -c "program  verify"     -c "program  verify"     -c "reset run"     -c "shutdown"

RC=1
if [  -eq 0 ]; then
    echo "[DONE] MA-74 flashed successfully!"
else
    echo "[ERROR] Flash failed (rc=)"
fi
exit 

