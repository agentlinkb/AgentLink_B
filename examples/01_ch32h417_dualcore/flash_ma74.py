#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""OpenOCD flash runner for MA-74 dual-core."""
import os
import sys
import subprocess

OPENOCD_BIN = r"D:/code/netlink/tool/MounRiverStudio/MounRiver_Studio2/resources/app/resources/win32/components/WCH/OpenOCD/OpenOCD/bin/openocd.exe"
OPENOCD_CFG = r"D:/code/netlink/tool/MounRiverStudio/MounRiver_Studio2/resources/app/resources/win32/components/WCH/OpenOCD/OpenOCD/bin/wch-dual-core.cfg"
V5F_ELF = "//wsl.localhost/Ubuntu-22.04/mnt/wsl/PHYSICALDRIVE0p2/code/AgentLink_B/examples/01_ch32h417_dualcore/V5F/ch32h417_v5f.elf"
V3F_ELF = "//wsl.localhost/Ubuntu-22.04/mnt/wsl/PHYSICALDRIVE0p2/code/AgentLink_B/examples/01_ch32h417_dualcore/V3F/ch32h417_v3f.elf"

def flash():
    cmds = [
        OPENOCD_BIN,
        "-f", OPENOCD_CFG,
        "-c", "chip_id CH32H417",
        "-c", "init",
        "-c", "targets wch_riscv.cpu.0",
        "-c", "halt",
        "-c", f"program {V5F_ELF} verify",
        "-c", f"program {V3F_ELF} verify",
        "-c", "reset run",
        "-c", "shutdown"
    ]
    print("[RUN] " + " ".join(cmds))
    res = subprocess.run(cmds)
    return res.returncode

if __name__ == '__main__':
    sys.exit(flash())
