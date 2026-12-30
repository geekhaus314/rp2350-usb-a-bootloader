#!/usr/bin/env python3
"""Add a constant offset to every flash target address in a UF2 file.

RP2350 rom_chain_image() maps the chained window to runtime address 0x10000000,
so the application ELF is linked at 0x10000000. The image is stored in flash
after the 64 KiB bootloader, so UF2 target addresses must be shifted by +64 KiB.
"""

import argparse
import struct
import sys
from pathlib import Path

UF2_BLOCK_SIZE = 512
UF2_MAGIC_START0 = 0x0A324655
UF2_MAGIC_START1 = 0x9E5D5157
UF2_MAGIC_END = 0x0AB16F30
FLASH_BASE = 0x10000000
# 0x10FFFF00 is the RP2350 absolute-family sentinel, not app payload.
FLASH_PAYLOAD_END = 0x10FFFF00


def main() -> int:
    parser = argparse.ArgumentParser(description="Offset flash addresses in a UF2 file.")
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("offset", type=lambda s: int(s, 0), help="Byte offset, e.g. 0x10000")
    args = parser.parse_args()

    raw = args.input.read_bytes()
    if len(raw) == 0 or len(raw) % UF2_BLOCK_SIZE != 0:
        raise ValueError(f"{args.input}: invalid UF2 size")

    out = bytearray()
    shifted = 0
    for i in range(0, len(raw), UF2_BLOCK_SIZE):
        block = bytearray(raw[i : i + UF2_BLOCK_SIZE])
        m0, m1 = struct.unpack_from("<II", block, 0)
        (m_end,) = struct.unpack_from("<I", block, 508)
        if m0 != UF2_MAGIC_START0 or m1 != UF2_MAGIC_START1 or m_end != UF2_MAGIC_END:
            raise ValueError(f"{args.input}: corrupt UF2 magic at block {i // UF2_BLOCK_SIZE}")
        addr = struct.unpack_from("<I", block, 12)[0]
        if FLASH_BASE <= addr < FLASH_PAYLOAD_END:
            new_addr = addr + args.offset
            if new_addr >= FLASH_PAYLOAD_END:
                raise ValueError(f"offset address 0x{new_addr:08X} leaves the flash window")
            struct.pack_into("<I", block, 12, new_addr)
            shifted += 1
        out.extend(block)

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(out)
    print(f"Offset {shifted} flash blocks by 0x{args.offset:X} -> {args.output}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
