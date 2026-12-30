#!/usr/bin/env python3
"""Verify bootloader, offset app, and combined UF2 occupy the expected flash windows."""

import argparse
import struct
import sys
from pathlib import Path

UF2_BLOCK_SIZE = 512
UF2_MAGIC_START0 = 0x0A324655
UF2_MAGIC_START1 = 0x9E5D5157
UF2_MAGIC_END = 0x0AB16F30

BOOT_BASE = 0x10000000
APP_STORE = 0x10010000
FLASH_END = 0x10200000  # 2 MiB


def flash_addrs(path: Path) -> list[int]:
    raw = path.read_bytes()
    if len(raw) == 0 or len(raw) % UF2_BLOCK_SIZE != 0:
        raise ValueError(f"{path}: invalid UF2 size")
    addrs: list[int] = []
    for i in range(0, len(raw), UF2_BLOCK_SIZE):
        block = raw[i : i + UF2_BLOCK_SIZE]
        m0, m1 = struct.unpack_from("<II", block, 0)
        (m_end,) = struct.unpack_from("<I", block, 508)
        if m0 != UF2_MAGIC_START0 or m1 != UF2_MAGIC_START1 or m_end != UF2_MAGIC_END:
            raise ValueError(f"{path}: corrupt UF2 magic")
        addr = struct.unpack_from("<I", block, 12)[0]
        if 0x10000000 <= addr < 0x10FFFF00:
            addrs.append(addr)
    if not addrs:
        raise ValueError(f"{path}: no flash payload blocks")
    return addrs


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--boot", type=Path, required=True)
    parser.add_argument("--app", type=Path, required=True)
    parser.add_argument("--combined", type=Path, required=True)
    args = parser.parse_args()

    boot = flash_addrs(args.boot)
    app = flash_addrs(args.app)
    combined = flash_addrs(args.combined)

    if min(boot) != BOOT_BASE:
        raise SystemExit(f"bootloader UF2 starts at 0x{min(boot):08X}, expected 0x{BOOT_BASE:08X}")
    if max(boot) >= APP_STORE:
        raise SystemExit(f"bootloader UF2 extends into the app window (max 0x{max(boot):08X})")
    if min(app) != APP_STORE:
        raise SystemExit(f"app UF2 starts at 0x{min(app):08X}, expected storage 0x{APP_STORE:08X}")
    if max(app) >= FLASH_END:
        raise SystemExit(f"app UF2 exceeds 2 MiB flash (max 0x{max(app):08X})")
    if min(combined) != BOOT_BASE or APP_STORE not in combined:
        raise SystemExit("combined UF2 is missing the bootloader or app window")
    if max(combined) >= FLASH_END:
        raise SystemExit("combined UF2 exceeds 2 MiB flash")

    print(
        f"UF2 layout OK: boot 0x{min(boot):08X}-0x{max(boot):08X}, "
        f"app store 0x{min(app):08X}-0x{max(app):08X}"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
