#!/usr/bin/env python3
"""Merge two RP2350 UF2 files into a single flashable UF2."""

import argparse
import struct
import sys
from collections import Counter, defaultdict
from pathlib import Path

UF2_BLOCK_SIZE = 512
UF2_MAGIC_START0 = 0x0A324655  # "UF2\n"
UF2_MAGIC_START1 = 0x9E5D5157
UF2_MAGIC_END = 0x0AB16F30
UF2_FLAG_FAMILY_ID_PRESENT = 0x00002000


def read_uf2_blocks(path: Path) -> list[bytearray]:
    raw = path.read_bytes()
    if len(raw) == 0 or len(raw) % UF2_BLOCK_SIZE != 0:
        raise ValueError(f"{path}: invalid UF2 size ({len(raw)} bytes, not a multiple of 512)")

    blocks: list[bytearray] = []
    for offset in range(0, len(raw), UF2_BLOCK_SIZE):
        block = bytearray(raw[offset : offset + UF2_BLOCK_SIZE])
        m0, m1 = struct.unpack_from("<II", block, 0)
        (m_end,) = struct.unpack_from("<I", block, 508)
        if m0 != UF2_MAGIC_START0 or m1 != UF2_MAGIC_START1 or m_end != UF2_MAGIC_END:
            raise ValueError(f"{path}: corrupt UF2 magic at block {offset // UF2_BLOCK_SIZE}")
        blocks.append(block)
    return blocks


def block_key(block: bytearray) -> int | None:
    flags = struct.unpack_from("<I", block, 8)[0]
    if flags & UF2_FLAG_FAMILY_ID_PRESENT:
        return struct.unpack_from("<I", block, 28)[0]
    return None


def main() -> int:
    parser = argparse.ArgumentParser(description="Merge RP2350 bootloader and app UF2 files.")
    parser.add_argument("output", type=Path, help="Output combined .uf2 path")
    parser.add_argument("inputs", nargs="+", type=Path, help="Input .uf2 files in order")
    args = parser.parse_args()

    all_blocks: list[bytearray] = []
    seen_addrs: dict[tuple[int | None, int], tuple[Path, bytearray]] = {}

    for uf2_path in args.inputs:
        for block in read_uf2_blocks(uf2_path):
            key = block_key(block)
            target_addr = struct.unpack_from("<I", block, 12)[0]
            addr_key = (key, target_addr)

            if addr_key in seen_addrs:
                prev_path, prev_block = seen_addrs[addr_key]
                if prev_path != uf2_path:
                    # RP2350 SDK UF2s share an identical absolute sentinel at 0x10FFFF00.
                    if prev_block != block:
                        raise ValueError(
                            f"Address overlap at 0x{target_addr:08X} (family={key}) "
                            f"between {prev_path} and {uf2_path}"
                        )
                    continue
            seen_addrs[addr_key] = (uf2_path, block)
            all_blocks.append(block)

    # Count total blocks per Family ID
    totals = Counter(block_key(b) for b in all_blocks)
    indices: defaultdict[int | None, int] = defaultdict(int)

    # Renumber blockNo (offset 20) and numBlocks (offset 24) per Family ID
    for block in all_blocks:
        key = block_key(block)
        struct.pack_into("<II", block, 20, indices[key], totals[key])
        indices[key] += 1

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("wb") as f:
        for block in all_blocks:
            f.write(block)

    print(f"Merged {len(all_blocks)} blocks from {len(args.inputs)} files -> {args.output}")
    for fam, count in totals.items():
        fam_str = f"0x{fam:08X}" if fam is not None else "no-family-id"
        print(f"  {fam_str}: {count} blocks")
    return 0


if __name__ == "__main__":
    sys.exit(main())
