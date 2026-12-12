# XCZU15EG (PZ-ZU15EG) 零侵入 PS 演示示例

本示例通过 **MAC-09 PORT3 (`1-1.3`, USBIP `0403:6014` Digilent JTAG-SMT2)** 挂载到宿主机 Vivado `hw_server` / `xsdb`，在不重烧 PL 比特流、不复位 PSU 的前提下实时运行以下两项实板控制与遥测：

1. **ZynqMP PS SYSMON 片内传感器遥测**（`0xFFA50800..0xFFA50818`）：
   - 实时采集芯片结温（°C）及 `VCC_PSINTLP`、`VCC_PSINTFP`、`VCC_PSAUX` 电压。
2. **底板 PS LED1 / LED2 开关与交替闪烁控制**（原子掩码写 `MASK_DATA_2_MSW = 0xFF0A0014`，回读校验 `DATA_2_RO = 0xFF0A0068`）：
   - `LED1 (D10)` -> `MIO72`（Bank 2 bit 20），经电平转换接 3.3V 阳极 LED，**低电平 `0` 点亮 / 高电平 `1` 熄灭**；
   - `LED2 (D11)` -> `MIO74`（Bank 2 bit 22），**低电平 `0` 点亮 / 高电平 `1` 熄灭**。

> **硬件说明（关于风扇）**：根据璞致 `PZ-ZU9_15EG` 开发板原理图 Sheet 5 (`FAN CON`)，风扇座 `J5` Pin2 经防反二极管 `D5` 直接连接 `VDD_12V`，未接任何 FPGA/PS 引脚或开关管，因此风扇上电常转，无法通过软件独立开关。

## 快速运行（Windows 32 位 Python）

确保已通过 AgentLink USBIP 挂载 `MAC-09` PORT3 (`1-1.3`)，然后运行：

```powershell
C:\Users\jason\AppData\Local\Programs\Python\Python313-32\python.exe \\wsl.localhost\Ubuntu-22.04\mnt\wsl\PHYSICALDRIVE0p2\code\AgentLink_B\fpga\xczu15eg_ps_demo\run_demo.py --action demo --cycles 4 --delay-ms 300
```

仅读取温度与电压：

```powershell
C:\Users\jason\AppData\Local\Programs\Python\Python313-32\python.exe \\wsl.localhost\Ubuntu-22.04\mnt\wsl\PHYSICALDRIVE0p2\code\AgentLink_B\fpga\xczu15eg_ps_demo\run_demo.py --action telemetry
```

单独开关 LED：

```powershell
C:\Users\jason\AppData\Local\Programs\Python\Python313-32\python.exe \\wsl.localhost\Ubuntu-22.04\mnt\wsl\PHYSICALDRIVE0p2\code\AgentLink_B\fpga\xczu15eg_ps_demo\run_demo.py --action led-off
C:\Users\jason\AppData\Local\Programs\Python\Python313-32\python.exe \\wsl.localhost\Ubuntu-22.04\mnt\wsl\PHYSICALDRIVE0p2\code\AgentLink_B\fpga\xczu15eg_ps_demo\run_demo.py --action led-on
```
