#!/usr/bin/env bash
set -euo pipefail

if [[ -z "${PICO_SDK_PATH:-}" ]]; then
    echo "Error: PICO_SDK_PATH is not set." >&2
    exit 1
fi

BASE_LD="$PICO_SDK_PATH/src/rp2_common/pico_crt0/rp2350/memmap_default.ld"
if [[ ! -f "$BASE_LD" ]]; then
    echo "Error: Could not find $BASE_LD" >&2
    exit 1
fi

cp "$PICO_SDK_PATH/external/pico_sdk_import.cmake" .
cp "$BASE_LD" bootloader/memmap_bootloader.ld
cp "$BASE_LD" app/memmap_app.ld

# Patch FLASH region in bootloader (64 KB @ 0x10000000)
sed -i 's|INCLUDE pico_flash_region.ld|FLASH(rx) : ORIGIN = 0x10000000, LENGTH = 64k|g' bootloader/memmap_bootloader.ld

# Patch FLASH region in app (1984 KB @ 0x10010000)
sed -i 's|INCLUDE pico_flash_region.ld|FLASH(rx) : ORIGIN = 0x10010000, LENGTH = 1984k|g' app/memmap_app.ld

echo "Linker scripts and pico_sdk_import.cmake configured."
