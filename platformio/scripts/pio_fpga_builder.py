import os
import subprocess

Import("env")


def _fpga_proj_dir(env):
    return os.path.join(env.get("PROJECT_DIR"), "fpga", "machxo3l_picorv32_soc")


def _run_cmd(cmd, cwd, env):
    print(f"[PIO-FPGA] Running: {' '.join(cmd)} (cwd={cwd})")
    res = subprocess.run(cmd, cwd=cwd)
    if res.returncode != 0:
        env.Exit(res.returncode)


def build_fpga_soc(target, source, env):
    proj_dir = _fpga_proj_dir(env)
    _run_cmd(["bash", "scripts/build.sh"], proj_dir, env)


def clean_build_fpga_soc(target, source, env):
    proj_dir = _fpga_proj_dir(env)
    _run_cmd(["bash", "scripts/build.sh", "clean"], proj_dir, env)


def flash_fpga_soc(target, source, env):
    proj_dir = _fpga_proj_dir(env)
    _run_cmd(["python3", "scripts/usbip_xo3l_tool.py", "jtag-flash", "--console"], proj_dir, env)


def flash_fpga_fw_only(target, source, env):
    proj_dir = _fpga_proj_dir(env)
    _run_cmd(["make", "-C", "firmware", "all"], proj_dir, env)
    _run_cmd(["python3", "scripts/usbip_xo3l_tool.py", "jtag-flash", "--fw-only", "--console"], proj_dir, env)


env.AddCustomTarget(
    name="custom_build",
    dependencies=None,
    actions=[build_fpga_soc],
    title="Build MachXO3L-6900C PicoRV32 SoC (OSS)",
    description="Builds RV32I firmware (GCC15) + FPGA bitstream (Yosys/NextPNR/ECPPack) + 512KB flash image",
)

env.AddCustomTarget(
    name="clean_build",
    dependencies=None,
    actions=[clean_build_fpga_soc],
    title="Clean & Build MachXO3L-6900C PicoRV32 SoC",
    description="Cleans build/firmware outputs and runs full open-source FPGA + RV32I build",
)

env.AddCustomTarget(
    name="flash_u6",
    dependencies=None,
    actions=[flash_fpga_soc],
    title="Flash External SPI Flash U6 (0x3A)",
    description="Flashes bitstream@0x000000 + firmware@0x040000 via hardware 0x3A bridge and checks UART",
)

env.AddCustomTarget(
    name="flash_fw",
    dependencies=None,
    actions=[flash_fpga_fw_only],
    title="Flash RV32I Firmware Only (0x040000)",
    description="Rebuilds RV32I firmware and fast-flashes 0x040000 via hardware 0x3A bridge",
)
