#!/bin/bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJ_DIR="$(dirname "$SCRIPT_DIR")"
FPGA_DIR="$(dirname "$PROJ_DIR")"
PROJ_NAME="$(basename "$PROJ_DIR")"
PENV="$FPGA_DIR/penv_linux/bin"

if [ "${1:-}" = "clean" ]; then
    rm -rf "$PROJ_DIR/build"/*
    make -C "$PROJ_DIR/firmware" clean
fi
mkdir -p "$PROJ_DIR/build"

echo "=== 1. Compiling RV32I Firmware (AgentLink_B Open-Source RISC-V GCC) ==="
make -C "$PROJ_DIR/firmware" all

# Run YoWASP tools from FPGA_DIR using relative paths so WASI sandbox sees both project & trellis-db-overlay
cd "$FPGA_DIR"

echo "=== 2. Yosys Synthesis (MachXO3L-6900C, family=xo3) ==="
"$PENV/yowasp-yosys" -q -p "synth_lattice -family xo3 -top soc_top -json $PROJ_NAME/build/soc_top.json" \
    "$PROJ_NAME/rtl/soc_top.v" \
    "$PROJ_NAME/rtl/picorv32_core.v" \
    "$PROJ_NAME/rtl/soc_bram.v" \
    "$PROJ_NAME/rtl/soc_spi_boot.v" \
    "$PROJ_NAME/rtl/uart_tx.v" \
    "$PROJ_NAME/rtl/uart_rx.v"

echo "=== 3. NextPNR Place & Route (LCMXO3L-6900C-5BG256C) ==="
"$PENV/yowasp-nextpnr-machxo2" \
    --device LCMXO3L-6900C-5BG256C \
    --json "$PROJ_NAME/build/soc_top.json" \
    --lpf "$PROJ_NAME/constraints/soc.lpf" \
    --textcfg "$PROJ_NAME/build/soc_top.config" \
    2>&1 | tee "$PROJ_NAME/build/nextpnr.log"

echo "=== 4. ECPPack Bitstream & SVF Generation (trellis-db-overlay) ==="
"$PENV/yowasp-ecppack" \
    --db trellis-db-overlay \
    "$PROJ_NAME/build/soc_top.config" \
    "$PROJ_NAME/build/soc_top.bit" \
    --svf "$PROJ_NAME/build/soc_top.svf"

echo "=== 5. Packing 512 KB External SPI Flash Image ==="
cd "$PROJ_DIR"
python3 scripts/pack_ext_flash.py build/soc_top.bit firmware/firmware.bin build/ext_flash_512k.bin

echo "=== [OK] Pure Open-Source Build Complete ==="
ls -lh build/soc_top.bit build/soc_top.svf firmware/firmware.bin build/ext_flash_512k.bin
