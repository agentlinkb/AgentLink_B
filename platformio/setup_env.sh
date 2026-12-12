#!/bin/bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"
SDK_ROOT="$(dirname "$SCRIPT_DIR")"
PYTHON_BIN="${PYTHON_BIN:-python3}"

echo "=== 1. Setting up PlatformIO Core (platformio/penv_linux) ==="
if [ ! -x "$SCRIPT_DIR/penv_linux/bin/pio" ]; then
    "$PYTHON_BIN" -m venv "$SCRIPT_DIR/penv_linux"
    "$SCRIPT_DIR/penv_linux/bin/pip" install --upgrade pip
    "$SCRIPT_DIR/penv_linux/bin/pip" install "platformio==6.2.0"
else
    echo "[SKIP] $SCRIPT_DIR/penv_linux/bin/pio already exists"
fi

echo "=== 2. Setting up Open-Source FPGA Toolchain (fpga/penv_linux) ==="
FPGA_PENV="$SDK_ROOT/fpga/penv_linux"
if [ ! -x "$FPGA_PENV/bin/yowasp-yosys" ]; then
    "$PYTHON_BIN" -m venv "$FPGA_PENV"
    "$FPGA_PENV/bin/pip" install --upgrade pip
    "$FPGA_PENV/bin/pip" install yowasp-yosys yowasp-nextpnr-machxo2 yowasp-ecppack
else
    echo "[SKIP] $FPGA_PENV/bin/yowasp-yosys already exists"
fi

echo "=== [OK] AgentLink SDK environments ready ==="
echo "Verify with:"
echo "  $SDK_ROOT/pio.sh --version"
echo "  $FPGA_PENV/bin/yowasp-yosys -V"
