import os
import subprocess
Import("env")

def build_dualcore(target, source, env):
    example_dir = os.path.join(env.get("PROJECT_DIR"), "examples", "01_ch32h417_dualcore")
    print(f"[PIO] Building CH32H417 dual-core in {example_dir}...")
    res = subprocess.run(["make"], cwd=example_dir)
    if res.returncode != 0:
        env.Exit(res.returncode)

env.AddCustomTarget(
    name="custom_build",
    dependencies=None,
    actions=[build_dualcore],
    title="Build CH32H417 Dual-Core Firmware",
    description="Builds V3F, V5F and merges dual-core binary"
)
