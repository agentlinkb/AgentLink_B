# XCZU15EG (PZ-ZU15EG) PL LED 全流程示例

本示例验证从 Verilog 源码经 **Vivado 2021.1 综合/布局布线/生成比特流**，到通过 **MAC-09 PORT3 (`1-1.3`, USBIP `0403:6014` Digilent JTAG-SMT2)** 下载新 Bitfile 到 PL 并回读硅片 `USERCODE` / `PL_DONE` 的完整闭环。

## 硬件与引脚

- **FPGA 型号**：`xczu15eg-ffvb1156-2-i`
- **差分时钟**：`sys_clk_p / sys_clk_n` = `AE5` (`DIFF_SSTL12`, 200MHz)
- **板载复位**：`sys_rstn` = `AH14` (`LVCMOS33`, 低有效)
- **PL 指示灯**：`led[0]` = `F10`（底板 `LED3 / D12`）、`led[1]` = `E10`（底板 `LED4 / D13`），互补 PWM 呼吸闪烁
- **比特流指纹**：`BITSTREAM.CONFIG.USERID = 32'hA515E601`

## 一键构建与实板下载（Windows 32 位 Python）

```powershell
C:\Users\jason\AppData\Local\Programs\Python\Python313-32\python.exe \\wsl.localhost\Ubuntu-22.04\mnt\wsl\PHYSICALDRIVE0p2\code\AgentLink_B\fpga\xczu15eg_led\run_build_and_flash.py --mode all
```

仅构建比特流（不下载）：

```powershell
C:\Users\jason\AppData\Local\Programs\Python\Python313-32\python.exe \\wsl.localhost\Ubuntu-22.04\mnt\wsl\PHYSICALDRIVE0p2\code\AgentLink_B\fpga\xczu15eg_led\run_build_and_flash.py --mode build
```

仅下载已构建的比特流：

```powershell
C:\Users\jason\AppData\Local\Programs\Python\Python313-32\python.exe \\wsl.localhost\Ubuntu-22.04\mnt\wsl\PHYSICALDRIVE0p2\code\AgentLink_B\fpga\xczu15eg_led\run_build_and_flash.py --mode flash
```
