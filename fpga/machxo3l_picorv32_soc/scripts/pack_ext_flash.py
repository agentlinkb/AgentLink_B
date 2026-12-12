#!/usr/bin/env python3
"""Pack MachXO3L bitstream (0x000000) + PicoRV32 firmware (0x040000) into 512 KB SPI Flash image."""
import os
import sys

FLASH_SIZE = 512 * 1024       # 4 Mbit (512 KB, U6 S25FL204K/208K/LE25U40CMD)
FW_OFFSET  = 0x040000         # 256 KB offset
FW_MAX     = 16 * 1024        # 16 KB on-chip EBR

def main():
    bit_path = sys.argv[1] if len(sys.argv) > 1 else "build/soc_top.bit"
    fw_path  = sys.argv[2] if len(sys.argv) > 2 else "firmware/firmware.bin"
    out_path = sys.argv[3] if len(sys.argv) > 3 else "build/ext_flash_512k.bin"

    bit = open(bit_path, "rb").read()
    fw  = open(fw_path, "rb").read()

    if len(bit) > FW_OFFSET:
        raise SystemExit(f"ERROR: bitstream ({len(bit)} bytes) exceeds FW_OFFSET (0x{FW_OFFSET:X})")
    if len(fw) == 0 or len(fw) > FW_MAX:
        raise SystemExit(f"ERROR: firmware ({len(fw)} bytes) must be 1..{FW_MAX} bytes")

    img = bytearray([0xFF] * FLASH_SIZE)
    img[0:len(bit)] = bit
    img[FW_OFFSET:FW_OFFSET + len(fw)] = fw

    with open(out_path, "wb") as f:
        f.write(img)

    first_word = int.from_bytes(fw[0:4], "little")
    print(f"Packed {out_path} ({len(img)} bytes):")
    print(f"  [0x000000] Bitstream : {len(bit)} bytes ({bit_path})")
    print(f"  [0x040000] Firmware  : {len(fw)} bytes ({fw_path}), word[0]=0x{first_word:08X}")
    if first_word in (0x00000000, 0xFFFFFFFF):
        raise SystemExit("ERROR: firmware word[0] cannot be 0x00000000 or 0xFFFFFFFF")

if __name__ == "__main__":
    main()
