# AgentLink_B Unified Embedded & FPGA SDK

Unified monorepo combining PlatformIO configuration, core protocols, multi-MCU BSPs, middleware, examples, host tools, and open-source FPGA SoC projects.

## Architecture
- **platformio/**: PlatformIO Core toolchain wrappers (`pio.sh`, `pio.bat`, `setup_env.sh`) and unified `platformio.ini`.
- **core/**: Hardware-agnostic communication protocols, telemetry, and OTA state machines.
- **bsp/**: Board Support Packages for CH32H417 (Dual-core RISC-V), STM32L476 / STM32L562, and GD32F407 (ARM Cortex-M).
- **middleware/**: USBIP server, CDC-ACM, and LWIP network stacks.
- **examples/**: Ready-to-run MCU reference projects (`01_ch32h417_dualcore`, `02_stm32l476_blinky`, `03_gd32f407_blinky`, `04_stm32l562_blinky`, `05_ch32h417_usbss_udisk`).
- **fpga/**: Open-source Lattice MachXO3L projects (`machxo3l_picorv32_soc`, `machxo3l_blinky`, `netlink_debug`, `trellis-db-overlay`) and Xilinx ZynqMP demos (`xczu15eg_led`, `xczu15eg_ps_demo`).
- **tools/**: Host-side diagnostic scripts, dual-core merger, and shared Makefile toolchain auto-detection (`tools/mk/riscv_toolchain.mk`).

## Quick Start (Linux)

```bash
# 1. Clone repository
git clone git@github.com:agentlinkb/AgentLink_B.git
cd AgentLink_B

# 2. Bootstrap PlatformIO Core, CommunityGD32Cores platform-gd32, YoWASP FPGA toolchain,
#    and verify RISC-V GCC availability
./setup_env.sh

# Optional: extract WCH MounRiver Linux Toolchain tarball (recommended for CH32H417 + PicoRV32 + WCH OpenOCD)
./setup_env.sh --mrs-tarball /path/to/MRS_Toolchain_Linux_X64_*.tar.xz

# Optional: install Ubuntu/Debian fallback RISC-V GCC via apt-get
./setup_env.sh --install-apt-riscv

# 3. Build targets
./pio.sh run -e machxo3l_picorv32_soc
./pio.sh run -e ch32h417_dualcore
./pio.sh run -e stm32l476
./pio.sh run -e disco_l562qe
./pio.sh run -d examples/03_gd32f407_blinky
```

### RISC-V GCC Auto-Detection & Override
All CH32H417 and `machxo3l_picorv32_soc` firmware Makefiles include `tools/mk/riscv_toolchain.mk`, which searches in order:
1. Local WCH MounRiver toolchain under `tools/toolchain/` (`Toolchain/RISC-V Embedded GCC12`, `GCC15`, or symlinks `riscv-wch-gcc12` / `riscv-wch-gcc15`).
2. System `PATH` (`riscv-wch-elf-gcc`, `riscv32-wch-elf-gcc`, `riscv64-unknown-elf-gcc`, `riscv32-unknown-elf-gcc`, `riscv-none-elf-gcc`, `riscv-none-embed-gcc`).
3. Explicit override at build time: `make RISCV_TOOLCHAIN=/path/to/bin` or `make RISCV_PREFIX=riscv32-wch-elf-`.
