# MachXO3L-6900C PicoRV32 External SPI Flash SoC (Pure Open-Source Toolchain)

完全基于 `AgentLink_B` 内置开源工具链构建的 MachXO3L-6900C RISC-V (`RV32I`) 软核工程，**零 Lattice 专有软件依赖、零 NVCM 消耗**：

- **FPGA 综合 / P&R / 打包**：`yowasp-yosys` → `yowasp-nextpnr-machxo2` → `yowasp-ecppack` + `trellis-db-overlay`
- **RV32I 固件编译**：`tools/toolchain/Toolchain/RISC-V Embedded GCC15` (`riscv32-wch-elf-gcc` 15.2.0)
- **外部 Flash 烧录与验收**：`scripts/usbip_xo3l_tool.py`（零 `sudo`，通过 MachXO3L 硬件 `0x3A` 透明桥直刷外部 `S25FL204K U6`）

## 外部 Flash (`U6`) 分区

- `0x000000 ~ 0x03FFFF` (256 KB)：FPGA Bitstream (`build/soc_top.bit`, ~206 KB)
- `0x040000 ~ 0x07FFFF` (256 KB)：PicoRV32 固件 (`firmware/firmware.bin`, 最大 16 KB，上电由 `soc_spi_boot` 自动搬入 16 KB 片内 EBR)

## 快速构建与烧录

```bash
cd /home/jason/code/AgentLink_B/fpga/machxo3l_picorv32_soc

# 1. 纯开源全流程编译（固件 + Yosys + NextPNR + ECPPack + 512KB 镜像打包）
bash scripts/build.sh clean

# 2. 通过硬件 0x3A 透明桥全量烧写外部 Flash U6 并冷启动验收串口
python3 scripts/usbip_xo3l_tool.py jtag-flash --console

# 3. 仅改 C 代码时快速重编并更新 0x040000 固件（免重编 FPGA，约 0.4s）
make -C firmware && python3 scripts/usbip_xo3l_tool.py jtag-flash --fw-only --console
```
