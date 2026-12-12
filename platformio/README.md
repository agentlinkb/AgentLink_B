# AgentLink SDK 自闭环 PlatformIO 运行环境

本目录为 AgentLink SDK 内嵌的**全自闭环（Self-contained / Portable）** PlatformIO 与工具链环境，无需在宿主机安装全局 PlatformIO，也无需依赖外部任何独立目录。

## 目录结构说明

- **`.platformio/`**：内部包含已下载并调优的 Platforms（ststm32 等）与 Packages（ARM GCC 跨平台双端工具链、CMSIS 框架、链接脚本等）。
- **`penv_win/`**：Windows 专属 PlatformIO 运行环境（基于 Python 32 位）。
- **`penv_linux/`**：Linux (WSL2 / Ubuntu) 专属 PlatformIO 运行环境。
- **`pio.bat`**：Windows 下的一键构建脚本，自动挂载内嵌环境并适配 UNC/网络路径编译参数。
- **`pio.sh`**：Linux 下的一键构建脚本，自动挂载内嵌环境。

## 使用方法

### 1. Windows 环境下编译（CMD 或 PowerShell）

```cmd
:: 编译 STM32L476 示例
\\wsl.localhost\Ubuntu-22.04\mnt\wsl\PHYSICALDRIVE0p2\code\AgentLink_B\platformio\pio.bat run -d \\wsl.localhost\Ubuntu-22.04\mnt\wsl\PHYSICALDRIVE0p2\code\AgentLink_B\examples\02_stm32l476_blinky
```

### 2. Linux / WSL2 环境下编译

```bash
cd /mnt/wsl/PHYSICALDRIVE0p2/code/AgentLink_B/platformio
./pio.sh run -d ../examples/02_stm32l476_blinky
```

## 注意事项

- 所有体积庞大的二进制环境（`.platformio/`、`penv_win/`、`penv_linux/`）均已由本目录下的 `.gitignore` 严格忽略，不会污染 Git 代码仓库。
- 外部原宿主机目录 `D:\code\PlatformIO\` 已完全废弃脱钩。
