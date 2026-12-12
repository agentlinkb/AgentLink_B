#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""CH32H417 固件合并脚本

merged.bin 只包含 Bootloader + V5F App（ISP 首次烧录）。
V3F App、压缩格式串 blob 通过 OTA 升级下发。

物理 Flash 布局 (下载基址 0x08000000):
   - 偏移 0x0000 ~ 0x3FFF (16KB)    : V3F Bootloader (merged.bin)
   - 偏移 0x4000 ~ 0x3BFFF (240KB)  : V5F App (merged.bin)
   - 偏移 0x40000 ~ 0x73FFF         : OTA 升级区 (200KB)
   - 偏移 0x74000 ~ 0x77FFF         : 压缩格式串 blob (~16KB, OTA 下发)
   - 偏移 0xE0000 ~ 0xEFFFF (64KB)  : V3F App (OTA 下发)
"""

import argparse
import sys
import os
from pathlib import Path

V5F_FLASH_OFFSET = 0x4000      # 紧跟 Bootloader (16KB)
V5F_MAX_SIZE = 240 * 1024       # 240KB
V3F_FLASH_OFFSET = 0xE0000     # Flash 末尾
V3F_MAX_SIZE = 64 * 1024       # 64KB
FMT_FLASH_OFFSET = 0x74000     # 压缩格式串 blob 偏移 → Flash 0x08074000

BOOTLOADER_MAX_SIZE = 16 * 1024 # 16KB

ERASE_VALUE = 0xFF

def merge(bootloader_bin: Path | None, v3f_bin: Path | None, v5f_bin: Path, output: Path, fmt_bin: Path | None = None) -> int:
    v5f_data = v5f_bin.read_bytes()
    v3f_data = v3f_bin.read_bytes() if v3f_bin else b""

    if bootloader_bin:
        boot_data = bootloader_bin.read_bytes()
        print(f"Loaded Bootloader: {len(boot_data)} bytes")
        if len(boot_data) > BOOTLOADER_MAX_SIZE:
            print(f"ERROR: Bootloader BIN ({len(boot_data)} bytes) exceeds {BOOTLOADER_MAX_SIZE} bytes limit!")
            return 1

        print(f"Loaded V5F App: {len(v5f_data)} bytes")
        if len(v5f_data) > V5F_MAX_SIZE:
            print(f"ERROR: V5F App BIN ({len(v5f_data)} bytes) exceeds {V5F_MAX_SIZE} bytes limit!")
            return 1

        if v3f_data:
            print(f"Loaded V3F App: {len(v3f_data)} bytes")
            if len(v3f_data) > V3F_MAX_SIZE:
                print(f"ERROR: V3F App BIN ({len(v3f_data)} bytes) exceeds {V3F_MAX_SIZE} bytes limit!")
                return 1
        else:
            print("Skipped V3F App (not provided)")
    else:
        boot_data = None
        print(f"Loaded V5F: {len(v5f_data)} bytes")
        if len(v5f_data) > V5F_MAX_SIZE:
            print(f"ERROR: V5F BIN ({len(v5f_data)} bytes) exceeds {V5F_MAX_SIZE} bytes limit!")
            return 1

    # 加载压缩格式串 blob
    fmt_data = b""
    if fmt_bin:
        fmt_data = fmt_bin.read_bytes()
        print(f"Loaded compressed fmt blob: {len(fmt_data)} bytes")
        if len(fmt_data) > (128 * 1024):
            print(f"ERROR: compressed blob ({len(fmt_data)} bytes) exceeds 128K limit!")
            return 1

    # 计算输出文件大小
    if v3f_data:
        # 有 V3F: 扩展到 V3F App 区域 (Flash 末尾 64KB)
        total_size = V3F_FLASH_OFFSET + V3F_MAX_SIZE
    else:
        # 无 V3F: 只覆盖到最后一个实际数据的末尾（调试阶段减小文件大小）
        max_end = V5F_FLASH_OFFSET + len(v5f_data)
        if fmt_data:
            max_end = max(max_end, FMT_FLASH_OFFSET + len(fmt_data))
        total_size = max_end
    total_size = (total_size + 3) & ~3  # 4字节对齐

    merged = bytearray([ERASE_VALUE] * total_size)

    # 填充数据
    if boot_data is not None:
        # 写入 Bootloader 数据 (偏移 0)
        merged[:len(boot_data)] = boot_data
        # 写入 V5F App 数据 (偏移 16KB = 0x4000)
        merged[V5F_FLASH_OFFSET:V5F_FLASH_OFFSET + len(v5f_data)] = v5f_data
        print(f"Merged layout (With Bootloader):")
        print(f"  [0x00000000 - 0x{len(boot_data):04X}] Bootloader")
        print(f"  [0x00004000 - 0x{V5F_FLASH_OFFSET+len(v5f_data):06X}] V5F App")
    else:
        # 无 Bootloader 兼容模式
        merged[V5F_FLASH_OFFSET:V5F_FLASH_OFFSET + len(v5f_data)] = v5f_data
        print(f"Merged layout (No Bootloader):")
        print(f"  [0x00004000 - 0x{V5F_FLASH_OFFSET+len(v5f_data):06X}] V5F App")

    # 写入压缩格式串 blob (偏移 0x74000 → Flash 0x08074000)
    if fmt_data:
        merged[FMT_FLASH_OFFSET:FMT_FLASH_OFFSET + len(fmt_data)] = fmt_data
        print(f"  [0x{FMT_FLASH_OFFSET:06X} - 0x{FMT_FLASH_OFFSET+len(fmt_data):06X}] Compressed fmt blob")

    # 写入 V3F App 数据 (偏移 0xE0000 → Flash 0x080E0000) — 可选
    if v3f_data:
        merged[V3F_FLASH_OFFSET:V3F_FLASH_OFFSET + len(v3f_data)] = v3f_data
        print(f"  [0x{V3F_FLASH_OFFSET:06X} - 0x{V3F_FLASH_OFFSET+len(v3f_data):06X}] V3F App")
    else:
        print("  V3F App: (skipped)")

    output.write_bytes(merged)
    print(f"Successfully generated merged firmware: {output} ({total_size} bytes)")
    return 0

def main():
    parser = argparse.ArgumentParser(description="CH32H417 双核及带 Bootloader 固件合并")
    parser.add_argument("--bootloader", help="V3F Bootloader BIN 文件路径 (可选)")
    parser.add_argument("--v3f", required=False, default=None, help="V3F App BIN 文件路径 (可选, 用户二次开发)")
    parser.add_argument("--v5f", required=True, help="V5F App BIN 文件路径")
    parser.add_argument("--fmt-bin", help="格式串 BIN 文件路径 (可选)")
    parser.add_argument("--output", "-o", default="merged.bin", help="输出合并文件路径 (默认: merged.bin)")
    args = parser.parse_args()

    v3f = Path(args.v3f) if args.v3f else None
    v5f = Path(args.v5f)
    output = Path(args.output)
    bootloader = Path(args.bootloader) if args.bootloader else None
    fmt_bin = Path(args.fmt_bin) if args.fmt_bin else None

    if bootloader and not bootloader.exists():
        print(f"ERROR: Bootloader BIN file not found: {bootloader}", file=sys.stderr)
        return 1
    if v3f and not v3f.exists():
        print(f"ERROR: V3F BIN file not found: {v3f}", file=sys.stderr)
        return 1
    if not v5f.exists():
        print(f"ERROR: V5F BIN file not found: {v5f}", file=sys.stderr)
        return 1
    if fmt_bin and not fmt_bin.exists():
        print(f"ERROR: Format strings BIN file not found: {fmt_bin}", file=sys.stderr)
        return 1

    return merge(bootloader, v3f, v5f, output, fmt_bin)

if __name__ == "__main__":
    sys.exit(main())
