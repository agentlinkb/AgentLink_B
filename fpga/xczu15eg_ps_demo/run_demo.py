#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
XCZU15EG (PZ-ZU15EG) 零侵入 PS 演示运行脚本：
- 通过 MAC-09 PORT3 (USBIP -> Digilent JTAG-SMT2) 连接 Vivado hw_server / xsdb；
- 读取 ZynqMP PS SYSMON 实时芯片温度与核心供电电压；
- 控制底板 PS LED1 (MIO72) / LED2 (MIO74) 开关与交替闪烁并校验回读电平；
- 整个过程不重烧 PL、不复位 PSU，保持运行中的 A53 核心零中断。
"""

from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
from typing import Dict, List, Optional


_DEFAULT_XSDB_CANDIDATES = (
    os.environ.get("VIVADO_XSDB", "").strip(),
    r"D:\vivado_2021.1\Vivado\2021.1\bin\xsdb.bat",
    r"D:\vivado_2021.1\Vitis\2021.1\bin\xsdb.bat",
    shutil.which("xsdb.bat") or "",
    shutil.which("xsdb") or "",
)


def find_xsdb(explicit: Optional[str] = None) -> str:
    if explicit:
        if os.path.isfile(explicit):
            return explicit
        raise FileNotFoundError(f"指定的 xsdb 路径不存在: {explicit}")
    for cand in _DEFAULT_XSDB_CANDIDATES:
        if cand and os.path.isfile(cand):
            return cand
    raise FileNotFoundError("未找到 Vivado xsdb，请通过 --xsdb 或环境变量 VIVADO_XSDB 指定路径")


def parse_kv_line(line: str, prefix: str) -> Optional[Dict[str, str]]:
    if not line.startswith(prefix):
        return None
    body = line[len(prefix) :].strip()
    out: Dict[str, str] = {}
    for tok in body.split():
        if "=" in tok:
            k, v = tok.split("=", 1)
            out[k.strip()] = v.strip()
    return out


def run_demo(
    *,
    action: str,
    cycles: int,
    delay_ms: int,
    url: str,
    xsdb_path: Optional[str] = None,
) -> int:
    xsdb = find_xsdb(xsdb_path)
    tcl_path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "xczu15eg_ps_demo.tcl")
    if not os.path.isfile(tcl_path):
        raise FileNotFoundError(f"缺少 Tcl 脚本: {tcl_path}")

    cmd = [
        xsdb,
        tcl_path,
        action.replace("-", "_"),
        str(cycles),
        str(delay_ms),
        url,
    ]
    proc = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8", errors="replace")
    stdout = proc.stdout or ""
    stderr = proc.stderr or ""

    if proc.returncode != 0 or "while executing" in stdout or "while executing" in stderr:
        print("=== XSDB EXECUTION FAILED ===", file=sys.stderr)
        print(stdout, file=sys.stderr)
        print(stderr, file=sys.stderr)
        return proc.returncode or 1

    sysmon_rows: List[Dict[str, str]] = []
    led_rows: List[Dict[str, str]] = []
    a53_lines: List[str] = []
    in_ap = False

    for raw in stdout.splitlines():
        line = raw.strip()
        if line == "=== AP_STATUS ===":
            in_ap = True
            continue
        if in_ap:
            if line:
                a53_lines.append(line)
            continue
        sm = parse_kv_line(line, "SYSMON:")
        if sm:
            sysmon_rows.append(sm)
            continue
        ld = parse_kv_line(line, "LED_STATE:")
        if ld:
            led_rows.append(ld)

    if sysmon_rows:
        sm = sysmon_rows[-1]
        print(
            f"[SYSMON] 芯片温度={sm.get('temp_c')} °C (raw={sm.get('raw_temp')}) | "
            f"VCC_PSINTLP={sm.get('vcc_psintlp')} V | "
            f"VCC_PSINTFP={sm.get('vcc_psintfp')} V | "
            f"VCC_PSAUX={sm.get('vcc_psaux')} V"
        )

    all_led_ok = True
    for row in led_rows:
        ok = row.get("ok") == "1"
        all_led_ok = all_led_ok and ok
        print(
            f"[LED] {row.get('step'):16s} | "
            f"LED1(MIO72)={'ON ' if row.get('led1_on') == '1' else 'OFF'} (pin={row.get('got_mio72')}) | "
            f"LED2(MIO74)={'ON ' if row.get('led2_on') == '1' else 'OFF'} (pin={row.get('got_mio74')}) | "
            f"DATA_2_RO={row.get('data_ro')} | {'OK' if ok else 'FAIL'}"
        )

    if a53_lines:
        print("[APU] 零侵入检查（目标 A53 核心状态）:")
        for ln in a53_lines:
            print(f"  {ln}")

    if not all_led_ok:
        print("[ERROR] 存在 LED 回读电平与期望不一致的步骤", file=sys.stderr)
        return 2
    if action in ("demo", "telemetry") and not sysmon_rows:
        print("[ERROR] 未获取到 SYSMON 遥测数据", file=sys.stderr)
        return 3
    if action in ("demo", "led-on", "led-off", "blink") and not led_rows:
        print("[ERROR] 未检测到任何 LED 控制步骤输出", file=sys.stderr)
        return 4

    print("[DONE] XCZU15EG 零侵入 PS 示例执行成功。")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="XCZU15EG (PZ-ZU15EG) 零侵入 PS SYSMON 与 LED 示例")
    parser.add_argument(
        "--action",
        choices=("demo", "telemetry", "led-on", "led-off", "blink"),
        default="demo",
        help="执行动作（默认 demo：先读 SYSMON，再闪烁并点亮 LED1/LED2）",
    )
    parser.add_argument("--cycles", type=int, default=4, help="闪烁循环次数（默认 4）")
    parser.add_argument("--delay-ms", type=int, default=350, help="每次状态切换间隔毫秒（默认 350）")
    parser.add_argument("--url", default="tcp:127.0.0.1:3121", help="Vivado hw_server URL")
    parser.add_argument("--xsdb", default=None, help="显式指定 xsdb.bat 路径")
    args = parser.parse_args()

    return run_demo(
        action=args.action,
        cycles=args.cycles,
        delay_ms=args.delay_ms,
        url=args.url,
        xsdb_path=args.xsdb,
    )


if __name__ == "__main__":
    raise SystemExit(main())
