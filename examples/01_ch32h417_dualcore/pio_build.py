Import("env")
import subprocess
import sys

def build_ch32h417(source, target, env):
    print("Executing CH32H417 Dual-Core compilation via Makefile...")
    res = subprocess.run(["make", "all"], shell=True)
    if res.returncode != 0:
        sys.exit(res.returncode)

env.AddCustomTarget(
    name="build_firmware",
    dependencies=None,
    actions=[build_ch32h417],
    title="Build CH32H417 Firmware",
    description="Compile V3F + V5F dual-core and merge into binary"
)

env.AddCustomTarget(
    name="flash",
    dependencies=None,
    actions=["make flash"],
    title="Flash CH32H417",
    description="Flash via OpenOCD"
)

# Run build by default
env.AlwaysBuild(env.Alias("custom_build", None, action=build_ch32h417))
