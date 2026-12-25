# rp2350-usb-a-bootloader

Custom C++17 second-stage bootloader (64 KB @ `0x10000000`) and application scaffold (1,984 KB @ `0x10010000`) for the **Waveshare RP2350-USB-A** using the Raspberry Pi Pico C/C++ SDK.

## Hardware Specifications & Constraints

| Feature | Detail |
| :--- | :--- |
| **MCU** | Raspberry Pi RP2350A (Dual-core Cortex-M33 / Hazard3) |
| **Flash** | **2 MB** (`PICO_FLASH_SIZE_BYTES=2097152`) — *half of a standard Pico 2* |
| **System Clock** | **120 MHz** (set in software for PIO-USB timing compatibility) |
| **Native USB** | USB-C (UF2 bootloader & CDC serial debug) |
| **USB-A Port (PIO)** | `GP12` (D+), `GP13` (D-) |
| **Onboard RGB LED** | WS2812 on `GP16` |

> **USB-A Host Mode Hardware Note:** Out of the box, the USB-A port has a `1.5 kΩ` pull-up resistor (`R13`) on `D+` for device mode. To use the port reliably in **USB Host mode** (e.g., keyboards/mice), remove `R13` and add `15 kΩ` pull-downs on `GP12`/`GP13` to `GND`. Removing `R13` disables device mode on the USB-A port.

## Build & Merge

```bash
export PICO_SDK_PATH=/path/to/pico-sdk
./scripts/setup_linker.sh
cmake -B build -G Ninja && cmake --build build

```

This builds `rp2350_bootloader.uf2`, `rp2350_app.uf2`, and merges them automatically into `build/rp2350_combined.uf2`.

## Flash & Verify

1. Hold **BOOT** while plugging in USB-C (or tapping **RESET**) to mount the `RP2350` drive.
2. Copy `build/rp2350_combined.uf2` onto the `RP2350` drive.
3. Open a serial monitor at **115200 baud** on the USB-C CDC port.
