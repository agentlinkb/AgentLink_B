# AgentLink Unified Embedded & FPGA SDK

Managed with Google `repo` for multi-repository modularity (`manifest.git` + 8 component repos).

## Architecture
- **platformio/**: PlatformIO Core toolchain wrappers (`pio.sh`, `pio.bat`, `setup_env.sh`) and unified `platformio.ini`.
- **core/**: Hardware-agnostic communication protocols, telemetry, and OTA state machines.
- **bsp/**: Board Support Packages for CH32H417 (Dual-core RISC-V), STM32L476 / STM32L562, and GD32F407 (ARM Cortex-M).
- **middleware/**: USBIP server, CDC-ACM, and LWIP network stacks.
- **examples/**: Ready-to-run MCU reference projects.
- **fpga/**: Pure open-source FPGA SoC projects (`machxo3l_picorv32_soc` + `trellis-db-overlay`).
- **tools/**: Host-side diagnostic scripts, dual-core merger, and OTA tools.

## Quick Start (Linux)

```bash
# 1. Sync all repositories (replace <ORG> with your GitHub org/username)
repo init -u https://github.com/<ORG>/manifest.git -b main
repo sync

# 2. Bootstrap local Python toolchains (PlatformIO + YoWASP Yosys/NextPNR/ECPPack)
./setup_env.sh

# 3. Build targets
./pio.sh run -e machxo3l_picorv32_soc
./pio.sh run -e ch32h417_dualcore
./pio.sh run -e stm32l476
./pio.sh run -e disco_l562qe
```
