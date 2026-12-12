#!/bin/bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"
SDK_ROOT="$(dirname "$SCRIPT_DIR")"
PYTHON_BIN="${PYTHON_BIN:-python3}"
GD32_PLATFORM_URL="https://github.com/CommunityGD32Cores/platform-gd32.git"
TOOLCHAIN_DIR="$SDK_ROOT/tools/toolchain"

MRS_TARBALL=""
INSTALL_APT_RISCV=0
SKIP_GD32=0
SKIP_FPGA=0

usage() {
    cat <<USAGE
Usage: $(basename "$0") [OPTIONS]

Bootstrap AgentLink_B local Python toolchains, CommunityGD32Cores platform,
and detect/configure RISC-V GCC toolchains.

Options:
  --mrs-tarball <file>   Extract WCH MRS_Toolchain_Linux_X64_*.tar.xz into tools/toolchain/
  --install-apt-riscv    Install Ubuntu/Debian fallback RISC-V GCC via apt-get
  --skip-gd32            Skip installing CommunityGD32Cores/platform-gd32
  --skip-fpga            Skip installing YoWASP open-source FPGA toolchain
  -h, --help             Show this help message
USAGE
}

while [ $# -gt 0 ]; do
    case "$1" in
        --mrs-tarball)
            MRS_TARBALL="${2:-}"
            if [ -z "$MRS_TARBALL" ] || [ ! -f "$MRS_TARBALL" ]; then
                echo "[ERROR] --mrs-tarball requires an existing .tar.xz file path" >&2
                exit 1
            fi
            shift 2
            ;;
        --install-apt-riscv)
            INSTALL_APT_RISCV=1
            shift
            ;;
        --skip-gd32)
            SKIP_GD32=1
            shift
            ;;
        --skip-fpga)
            SKIP_FPGA=1
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "[ERROR] Unknown argument: $1" >&2
            usage >&2
            exit 1
            ;;
    esac
done

echo "=== 1. Setting up PlatformIO Core (platformio/penv_linux) ==="
if [ ! -x "$SCRIPT_DIR/penv_linux/bin/pio" ]; then
    "$PYTHON_BIN" -m venv "$SCRIPT_DIR/penv_linux"
    "$SCRIPT_DIR/penv_linux/bin/pip" install --upgrade pip
    "$SCRIPT_DIR/penv_linux/bin/pip" install "platformio==6.2.0"
else
    echo "[SKIP] $SCRIPT_DIR/penv_linux/bin/pio already exists"
fi

echo "=== 2. Installing Community GD32 Platform (CommunityGD32Cores/platform-gd32) ==="
if [ "$SKIP_GD32" -eq 1 ]; then
    echo "[SKIP] Skipped GD32 platform installation (--skip-gd32)"
elif [ -d "$SCRIPT_DIR/.platformio/platforms/gd32" ]; then
    echo "[SKIP] GD32 platform already installed at $SCRIPT_DIR/.platformio/platforms/gd32"
else
    "$SDK_ROOT/pio.sh" pkg install -g -p "$GD32_PLATFORM_URL"
fi

echo "=== 3. Setting up Open-Source FPGA Toolchain (fpga/penv_linux) ==="
FPGA_PENV="$SDK_ROOT/fpga/penv_linux"
if [ "$SKIP_FPGA" -eq 1 ]; then
    echo "[SKIP] Skipped FPGA YoWASP toolchain (--skip-fpga)"
elif [ ! -x "$FPGA_PENV/bin/yowasp-yosys" ]; then
    "$PYTHON_BIN" -m venv "$FPGA_PENV"
    "$FPGA_PENV/bin/pip" install --upgrade pip
    "$FPGA_PENV/bin/pip" install yowasp-yosys yowasp-nextpnr-machxo2 yowasp-ecppack
else
    echo "[SKIP] $FPGA_PENV/bin/yowasp-yosys already exists"
fi

echo "=== 4. Detecting / Configuring RISC-V GCC & WCH OpenOCD Toolchain ==="
mkdir -p "$TOOLCHAIN_DIR"

# Auto-discover MRS tarball placed under tools/toolchain/ if --mrs-tarball not specified
if [ -z "$MRS_TARBALL" ] && [ ! -d "$TOOLCHAIN_DIR/Toolchain" ]; then
    for cand in "$TOOLCHAIN_DIR"/MRS_Toolchain_Linux_*.tar.xz; do
        if [ -f "$cand" ]; then
            MRS_TARBALL="$cand"
            break
        fi
    done
fi

if [ -n "$MRS_TARBALL" ]; then
    echo "[INFO] Extracting WCH MounRiver toolchain: $MRS_TARBALL -> $TOOLCHAIN_DIR"
    tar -xf "$MRS_TARBALL" -C "$TOOLCHAIN_DIR"
fi

# Create space-free convenience symlinks when WCH MRS Toolchain layout is present
if [ -d "$TOOLCHAIN_DIR/Toolchain/RISC-V Embedded GCC12" ] && [ ! -e "$TOOLCHAIN_DIR/riscv-wch-gcc12" ]; then
    ln -s "Toolchain/RISC-V Embedded GCC12" "$TOOLCHAIN_DIR/riscv-wch-gcc12"
fi
if [ -d "$TOOLCHAIN_DIR/Toolchain/RISC-V Embedded GCC15" ] && [ ! -e "$TOOLCHAIN_DIR/riscv-wch-gcc15" ]; then
    ln -s "Toolchain/RISC-V Embedded GCC15" "$TOOLCHAIN_DIR/riscv-wch-gcc15"
fi
if [ -d "$TOOLCHAIN_DIR/OpenOCD/OpenOCD" ] && [ ! -e "$TOOLCHAIN_DIR/openocd" ]; then
    ln -s "OpenOCD/OpenOCD" "$TOOLCHAIN_DIR/openocd"
fi

detect_riscv() {
    RISCV_FOUND=""
    RISCV_KIND=""
    local cands=(
        "$TOOLCHAIN_DIR/Toolchain/RISC-V Embedded GCC12/bin/riscv-wch-elf-gcc|wch"
        "$TOOLCHAIN_DIR/riscv-wch-gcc12/bin/riscv-wch-elf-gcc|wch"
        "$TOOLCHAIN_DIR/Toolchain/RISC-V Embedded GCC15/bin/riscv32-wch-elf-gcc|wch"
        "$TOOLCHAIN_DIR/riscv-wch-gcc15/bin/riscv32-wch-elf-gcc|wch"
        "$TOOLCHAIN_DIR/Toolchain/RISC-V Embedded GCC/bin/riscv-none-embed-gcc|wch"
    )
    for entry in "${cands[@]}"; do
        local p="${entry%|*}"
        local k="${entry#*|}"
        if [ -x "$p" ]; then
            RISCV_FOUND="$p"
            RISCV_KIND="$k"
            return 0
        fi
    done
    for cmd in riscv-wch-elf-gcc riscv32-wch-elf-gcc riscv64-unknown-elf-gcc riscv32-unknown-elf-gcc riscv-none-elf-gcc riscv-none-embed-gcc; do
        if command -v "$cmd" >/dev/null 2>&1; then
            RISCV_FOUND="$(command -v "$cmd")"
            case "$cmd" in
                *wch*) RISCV_KIND="wch" ;;
                *)     RISCV_KIND="generic" ;;
            esac
            return 0
        fi
    done
    return 1
}

if ! detect_riscv && [ "$INSTALL_APT_RISCV" -eq 1 ]; then
    if command -v apt-get >/dev/null 2>&1; then
        echo "[INFO] Installing fallback RISC-V GCC via apt-get..."
        sudo apt-get update
        sudo apt-get install -y gcc-riscv64-unknown-elf picolibc-riscv64-unknown-elf
        detect_riscv || true
    else
        echo "[WARN] apt-get not available on this host; skipping --install-apt-riscv"
    fi
fi

echo ""
echo "=== AgentLink_B Environment Summary ==="
if [ -x "$SCRIPT_DIR/penv_linux/bin/pio" ]; then
    echo "  [OK] PlatformIO : $("$SDK_ROOT/pio.sh" --version)"
else
    echo "  [MISSING] PlatformIO"
fi

if [ -d "$SCRIPT_DIR/.platformio/platforms/gd32" ]; then
    echo "  [OK] GD32 PIO   : CommunityGD32Cores/platform-gd32 installed"
else
    echo "  [INFO] GD32 PIO : not pre-installed (will auto-install on first gd32f407 build)"
fi

if [ -x "$FPGA_PENV/bin/yowasp-yosys" ]; then
    echo "  [OK] FPGA OSS   : $("$FPGA_PENV/bin/yowasp-yosys" -V)"
else
    echo "  [INFO] FPGA OSS : not installed"
fi

if [ -n "${RISCV_FOUND:-}" ]; then
    ver="$("$RISCV_FOUND" --version 2>/dev/null | head -n 1)"
    if [ "$RISCV_KIND" = "wch" ]; then
        echo "  [OK] RISC-V GCC : $RISCV_FOUND ($ver)"
    else
        echo "  [OK/FALLBACK] RISC-V GCC : $RISCV_FOUND ($ver)"
        echo "       Note: Generic RISC-V GCC works as fallback for RV32I/RV32IMAC targets."
        echo "       For full WCH CH32H417 + OpenOCD support, optionally install WCH MRS Toolchain."
    fi
else
    echo "  [WARN] RISC-V GCC : NOT FOUND (required for CH32H417 & machxo3l_picorv32_soc firmware)"
    echo ""
    echo "  Install one of the following RISC-V toolchains:"
    echo "    Option A (Recommended - WCH MounRiver Toolchain + WCH OpenOCD):"
    echo "      1. Download MRS_Toolchain_Linux_X64_*.tar.xz from https://www.mounriver.com/download"
    echo "      2. Run: ./setup_env.sh --mrs-tarball /path/to/MRS_Toolchain_Linux_X64_*.tar.xz"
    echo "    Option B (Quick fallback on Ubuntu/Debian):"
    echo "      ./setup_env.sh --install-apt-riscv"
    echo "      (or: sudo apt-get install -y gcc-riscv64-unknown-elf picolibc-riscv64-unknown-elf)"
    echo "    Option C (Custom path at build time):"
    echo "      make RISCV_TOOLCHAIN=/path/to/riscv-gcc/bin"
fi

if [ -x "$TOOLCHAIN_DIR/OpenOCD/OpenOCD/bin/openocd" ] || [ -x "$TOOLCHAIN_DIR/openocd/bin/openocd" ]; then
    echo "  [OK] WCH OpenOCD: detected in tools/toolchain/"
fi

echo ""
echo "Verify / build targets:"
echo "  ./pio.sh run -e machxo3l_picorv32_soc"
echo "  ./pio.sh run -e ch32h417_dualcore"
echo "  ./pio.sh run -e stm32l476"
echo "  ./pio.sh run -e disco_l562qe"
echo "  ./pio.sh run -d examples/03_gd32f407_blinky"
