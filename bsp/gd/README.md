# AgentLink BSP - GigaDevice GD32

GD32F4xx (ARM Cortex-M4F) support through the PlatformIO community platform
`gd32` (CommunityGD32Cores/platform-gd32) with the **SPL** framework.

## Supported products

| Product | SoC | Core | Flash | RAM | Env | Debug wire |
|---|---|---|---|---|---|---|
| GD32F407 node (powered from MAC-74 USB HUB PORT4) | GD32F407VGT6 | Cortex-M4F @168 MHz | 1024 KB | 128 KB SRAM + 64 KB CCM | `gd32f407` | 2-wire SWD |

## Link regions (verified against firmware.map)

```
FLASH   0x08000000  0x100000  (1 MB)   code + rodata
RAM     0x20000000  0x20000   (128 KB) .data/.bss/heap/stack, OpenOCD work area
CCRAM   0x10000000  0x10000   (64 KB)  tightly coupled, not used as debug work area
```

## Files

```
bsp/gd/include/bsp_gd.h                     common BSP guard / future pin mapping
bsp/gd/openocd_gd32f407_agentlink.cfg       SWD bring-up through the AgentLink probe
examples/03_gd32f407_blinky/                reference project (USART0 PA9 heartbeat)
```

## Vendored tooling (offline)

The PlatformIO core dir is vendored under `platformio/.platformio/`:

```
platforms/gd32                       community platform (name: gd32)
packages/framework-spl-gd32          GD32 SPL + CMSIS + startup_gd32f407_427.S
packages/toolchain-gccarmnoneeabi    GNU Arm Embedded 9.2.1 (1.90201.0)
packages/tool-openocd-gd32           OpenOCD for upload/debug
```

`platform = gd32` therefore resolves locally, without hitting the registry. On a fresh
machine restore it with:

```bash
./pio.sh platform install https://github.com/CommunityGD32Cores/platform-gd32.git
```

## Console / reset wiring on the AgentLink GD32 node

- USART0 TX = PA9 (AF7), 115200 8N1
- SWD: SWCLK = bridge PF14, SWDIO = bridge PC1 (10 K pull-up), common GND
- NRST driven by bridge PF2 -> `reset_config srst_only`
- VBUS of MAC-74 HUB PORT4 feeds the node (remote power-cycle: `diag:portpwr 4 off/on`)

## Verified on hardware (2026-09-26)

Compile chain and the physical SWD path are both proven. Bring-up goes through the
board-side `target` diag family (HTTP control API of the desktop relay,
`127.0.0.1:18602`; board = MAC-74 / `9c-7f-64-16-04-74`):

```bash
# 1) which target the bridge is configured for
curl.exe -X POST http://127.0.0.1:18602/cmd -H "Content-Type: application/json" \
  -d '{"cmd":"diag:target get","ip":"192.168.71.37"}'

# 2) SWD attach + DP IDCODE
curl.exe -X POST http://127.0.0.1:18602/cmd -H "Content-Type: application/json" \
  -d '{"cmd":"diag:target probe","ip":"192.168.71.37","timeout_s":25}'

# 3) full walk: DP -> AHB-AP -> halted core -> memory read
curl.exe -X POST http://127.0.0.1:18602/cmd -H "Content-Type: application/json" \
  -d '{"cmd":"diag:target step","ip":"192.168.71.37","timeout_s":30}'
```

Measured result on this bench:

| Check | Value | Meaning |
|---|---|---|
| `target probe` | `idcode 0x2BA01477`, `matched:true` | GD32F4xx SW-DP answers on the 2-wire link |
| DPIDR | `0x2BA01477` | ARM CoreSight SW-DP, not an ST ID - hence `set CPUTAPID 0` |
| CTRL/STAT | `0xF0000000` | sticky OK, powered, debug domain alive |
| AP IDR | `0x24770011` | AHB-AP present, memory / flash access works |
| DHCSR | `0x03010000` | core halted under debugger, DBGEN asserted |
| CPUID | `0x410FC241` | Cortex-M4 r0p1, matches GD32F407 (CM4F) |
| vector[0] | `0x20000878` | initial MSP read back from `0x08000000`, so flash holds an image |
| `step` | `rc:0 step:8 "All probe steps PASSED!"` | end-to-end SWD master path OK |

Caveat on the `step` payload: its `cr` / `sr` / `val0` fields are read from
`0x40022010` / `0x40022014`, i.e. **STM32L4** FLASH registers. They are not the
GD32F407 FMC (base `0x40023C00`), so both came back `0x00000000` and carry no
meaning here. DPIDR / CTRL-STAT / AP IDR / DHCSR / CPUID are chip-agnostic and are
the ones that prove the link.

## Flash path status

| Path | State | Note |
|---|---|---|
| `pio.sh run` (elf/bin/lst/map) | works | verified, see examples/03 README |
| attach / read memory / halt / reset over the bridge | works | `diag:target ...` (table above) |
| `pio.sh run -t upload` (OpenOCD + `cmsis-dap`) | not wired yet | needs a CMSIS-DAP device visible to the PC host; `bsp/gd/openocd_gd32f407_agentlink.cfg` is ready for it |
| `diag:target flash_run` / `mass_erase` | **do not use on GD32** | board-side routines are hard-coded for STM32L4: FLASH key/CR/SR at `0x40022008/14/10` plus a built-in 1176-byte image. Wrong controller for the GD32F407 FMC (`0x40023C00`), so they can neither program nor erase it and may leave the target mis-unlocked |

### What is still missing for a one-command `pio run -t upload`

1. A CMSIS-DAP endpoint on the PC host. The MAC-74 firmware already implements a full
   DAP responder (`User/dap_handler.c`) reachable over the SymbIO binary channel
   `cmd=0x20`, and `tool/agentlink_probe` is the intended PC-side shim, but it still
   speaks the never-implemented `diag:arm_swd ...` set instead. Either port
   `protocols/cmsis_dap.py` onto the `0x20` channel or add a DAP-over-TCP/usbip
   device; then `bsp/gd/openocd_gd32f407_agentlink.cfg` works as-is.
2. A GD32F407 (FMC) programming routine on the board, or the OpenOCD `stm32f4x`
   flash algorithm through path 1, which is the recommended route.
