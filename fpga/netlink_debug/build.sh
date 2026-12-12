#!/bin/bash
set -e

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
FPGA_DIR="$(dirname "$DIR")"
PENV="$FPGA_DIR/penv_linux/bin"
DB_OVERLAY="$FPGA_DIR/trellis-db-overlay"

echo "=== 1. Yosys 综合 (MachXO3) ==="
$PENV/yowasp-yosys -p "synth_lattice -family xo3 -json $DIR/netlink_debug.json" $DIR/netlink_debug.v

echo "=== 2. NextPNR 布局布线 ==="
$PENV/yowasp-nextpnr-machxo2 \
    --device LCMXO3L-6900C-5BG256C \
    --json $DIR/netlink_debug.json \
    --lpf $DIR/netlink_debug.lpf \
    --textcfg $DIR/netlink_debug.config

echo "=== 3. ECPPack 打包生成 BIT 与 SVF ==="
$PENV/yowasp-ecppack \
    --db $DB_OVERLAY \
    $DIR/netlink_debug.config \
    $DIR/netlink_debug.bit \
    --svf $DIR/netlink_debug.svf

echo "=== [OK] 构建成功: $DIR/netlink_debug.svf ==="
ls -lh $DIR/netlink_debug.svf
