# GD32F407 bring-up demo

GigaDevice GD32F407VGT6 (ARM Cortex-M4F @ 168 MHz) reference project: USART0
PA9 heartbeat at 115200 8N1, built with the PlatformIO community `gd32` platform
and the SPL framework.

## Build (from this directory)

```bash
../../pio.sh run            # default_envs = gd32f407
../../pio.sh run -t upload  # flash over SWD (cmsis-dap) - needs the PC-side DAP bridge
../../pio.sh device monitor # USART0 console
```

The repository root `platformio.ini` also declares `[env:gd32f407]` so that the
GD32 node shows up in unified tooling/CI; run the build from this directory
(PlatformIO does not support a per-env `src_dir`).

Expected output (verified):

```
PLATFORM: GD GD32 (1.0.0) > GD32F407VG (192k RAM, 1024k Flash)
HARDWARE: GD32F407VGT6 168MHz, 128KB RAM, 1MB Flash
RAM:   0.0% (used 36 bytes from 131072 bytes)
Flash: 0.2% (used 2152 bytes from 1048576 bytes)
[SUCCESS]
```

Artifacts: `.pio/build/gd32f407/firmware.{elf,bin,lst,map}`

## Flash / debug through the AgentLink SWD bridge

Wiring: SWCLK = bridge PF14, SWDIO = bridge PC1 (10 K pull-up), common GND,
NRST = bridge PF2, node powered from MAC-74 USB HUB PORT4.

Attach is already verified from the board side (see bsp/gd/README.md, section
"Verified on hardware"): DPIDR 0x2BA01477, AP IDR 0x24770011, CPUID 0x410FC241,
initial MSP 0x20000878 read back from 0x08000000.

The OpenOCD cfg below expects a CMSIS-DAP probe on USB (0x1209:0x0002), which is
published by the AgentLink probe bridge on the PC host. Without it,
`pio run -t upload` stops at adapter discovery while `pio run` stays green.

```bash
openocd -s <openocd>/share/openocd/scripts \
  -f ../../bsp/gd/openocd_gd32f407_agentlink.cfg \
  -c "program .pio/build/gd32f407/firmware.elf verify reset exit"
```

GD32F407 reports its own DP ID, hence `set CPUTAPID 0` in the cfg; the STM32F4
flash algorithm is used (`openocd_target = stm32f4x`).

Do **not** reach for the board-side `diag:target flash_run` / `mass_erase` to
shortcut this: those routines are hard-coded to STM32L4 flash registers and cannot
program a GD32F407. See `bsp/gd/README.md` for the full status table.
