#!/usr/bin/env bash
set -euo pipefail

if [[ -z "${PICO_SDK_PATH:-}" ]]; then
    echo "Error: PICO_SDK_PATH is not set." >&2
    exit 1
fi

IMPORT_CMAKE="$PICO_SDK_PATH/external/pico_sdk_import.cmake"
if [[ ! -f "$IMPORT_CMAKE" ]]; then
    echo "Error: Could not find $IMPORT_CMAKE" >&2
    exit 1
fi

# SDK 2.2+ keeps the RP2350 memmap under src/rp2350; older 2.x trees used pico_crt0.
BASE_LD=""
for candidate in \
    "$PICO_SDK_PATH/src/rp2350/pico_platform/memmap_default.ld" \
    "$PICO_SDK_PATH/src/rp2_common/pico_crt0/rp2350/memmap_default.ld"
do
    if [[ -f "$candidate" ]]; then
        BASE_LD="$candidate"
        break
    fi
done

if [[ -z "$BASE_LD" ]]; then
    echo "Error: Could not find an RP2350 memmap_default.ld under $PICO_SDK_PATH" >&2
    exit 1
fi

cp "$IMPORT_CMAKE" .
echo "Configured pico_sdk_import.cmake (memmap: $BASE_LD)."
echo "Flash windows are applied with pico_override_flash_size() in CMake."
