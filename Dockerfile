# AgentLink_B Cloud-Only Firmware & FPGA Builder Image
# Includes PlatformIO Core 6.2.0 (STM32 + GD32), YoWASP open-source FPGA toolchain,
# RISC-V GCC + picolibc, and optional WCH MounRiver Studio (MRS) toolchain.
FROM ubuntu:24.04

ARG DEBIAN_FRONTEND=noninteractive
ARG PLATFORMIO_VERSION=6.2.0
ARG MRS_TARBALL_URL=""

ENV LANG=C.UTF-8 \
    LC_ALL=C.UTF-8 \
    PLATFORMIO_CORE_DIR=/opt/platformio \
    PATH="/opt/fpga-penv/bin:/opt/pio-penv/bin:/opt/wch-toolchain/bin:${PATH}"

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    ca-certificates \
    curl \
    git \
    libusb-1.0-0 \
    make \
    ninja-build \
    python3 \
    python3-pip \
    python3-venv \
    tar \
    unzip \
    xz-utils \
    gcc-riscv64-unknown-elf \
    picolibc-riscv64-unknown-elf \
    && rm -rf /var/lib/apt/lists/*

# PlatformIO Core 6.2.0 + embedded platforms (STM32, GD32)
RUN python3 -m venv /opt/pio-penv \
    && /opt/pio-penv/bin/pip install --no-cache-dir --upgrade pip \
    && /opt/pio-penv/bin/pip install --no-cache-dir "platformio==${PLATFORMIO_VERSION}" \
    && mkdir -p "${PLATFORMIO_CORE_DIR}" \
    && /opt/pio-penv/bin/pio pkg install -g -p ststm32 \
    && /opt/pio-penv/bin/pio pkg install -g -p "https://github.com/CommunityGD32Cores/platform-gd32.git" \
    && /opt/pio-penv/bin/pio system prune --force || true

# YoWASP open-source FPGA toolchain (MachXO3L / ECP5 / PicoRV32 SoC)
RUN python3 -m venv /opt/fpga-penv \
    && /opt/fpga-penv/bin/pip install --no-cache-dir --upgrade pip \
    && /opt/fpga-penv/bin/pip install --no-cache-dir \
        yowasp-yosys==0.70.0.0.post1259 \
        yowasp-nextpnr-machxo2 \
        yowasp-nextpnr-ecp5

# Optional WCH / MounRiver Studio (MRS) toolchain for CH32H417 dual-core builds
RUN if [ -n "${MRS_TARBALL_URL}" ]; then \
        echo "Installing optional WCH toolchain from MRS_TARBALL_URL..."; \
        mkdir -p /opt/wch-toolchain; \
        curl -fsSL "${MRS_TARBALL_URL}" -o /tmp/mrs_toolchain.tar.xz; \
        tar -xf /tmp/mrs_toolchain.tar.xz -C /opt/wch-toolchain --strip-components=1; \
        rm -f /tmp/mrs_toolchain.tar.xz; \
    else \
        echo "MRS_TARBALL_URL not set; skipping optional WCH MRS toolchain."; \
    fi

# Sanity checks
RUN set -eu; \
    pio --version; \
    pio pkg list -g --only-platforms; \
    yowasp-yosys --version; \
    yowasp-nextpnr-machxo2 --version; \
    yowasp-ecppack --version; \
    riscv64-unknown-elf-gcc --version | head -n 1; \
    ls -d /usr/lib/picolibc* /usr/include/picolibc* 2>/dev/null || true

WORKDIR /workspace
CMD ["/bin/bash"]
