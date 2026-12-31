# gridOS on the Waveshare RP2350-USB-A

Custom C++17 second-stage bootloader (64 KB stored at `0x10000000`) and **gridOS** application for the **Waveshare RP2350-USB-A**, built with the Raspberry Pi Pico C/C++ SDK.

gridOS is a small dual-core kernel and USB-C serial CLI written for this board. It is not a FreeRTOS port.

## Hardware

| Feature | Detail |
| :--- | :--- |
| **MCU** | Raspberry Pi RP2350A (dual Cortex-M33) |
| **Flash** | 2 MB |
| **Default clock** | 150 MHz (datasheet `clk_sys`). `clock 120` restores 120 MHz for future PIO-USB work |
| **Native USB** | USB-C CDC serial for the CLI |
| **USB-A port (PIO)** | `GP12` (D+), `GP13` (D-). Reserved. This firmware does not use USB-A |
| **Onboard RGB LED** | WS2812 on `GP16` |
| **Fan PWM** | `GP10` by default (`gridos/include/gridos/config.h`) |

Header P1 exposes `GP0`–`GP10` and `GP26`–`GP29`. `GP12`, `GP13`, and `GP16` are not on that header.

## Build

```bash
export PICO_SDK_PATH=/path/to/pico-sdk
./scripts/setup_linker.sh
cmake -B build -G Ninja && cmake --build build
```

This produces:

- `build/bootloader/rp2350_bootloader.uf2`
- `build/app/rp2350_app.uf2` (runtime addresses at `0x10000000`)
- `build/app/rp2350_app_store.uf2` (same image shifted to storage `0x10010000`)
- `build/rp2350_combined.uf2`

Host tests for the scheduler, CLI parser, and fan policy:

```bash
cmake -S tests -B build-host && cmake --build build-host && ctest --test-dir build-host --output-on-failure
```

## Flash

1. Hold **BOOT** while plugging in USB-C (or tapping **RESET**) to mount the `RP2350` drive.
2. Copy `build/rp2350_combined.uf2` onto the drive.
3. Open a serial monitor on the USB-C CDC port. The CLI does not depend on a fixed baud rate.

### Linux command-line setup and flash

From a Linux terminal, install the build tools, clone this repository and the Pico SDK, then build the combined UF2:

```bash
sudo apt-get update
sudo apt-get install -y git cmake ninja-build gcc-arm-none-eabi \
  libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib python3 udisks2 picocom
mkdir -p ~/src
cd ~/src
git clone https://github.com/geekhaus314/rp2350-usb-a-bootloader.git
git clone --depth 1 --recurse-submodules https://github.com/raspberrypi/pico-sdk.git
cd rp2350-usb-a-bootloader
export PICO_SDK_PATH="$HOME/src/pico-sdk"
./scripts/setup_linker.sh
cmake -S . -B build -G Ninja
cmake --build build
```

Put the board in BOOTSEL mode (hold **BOOT** while plugging it in, or hold **BOOT** and tap **RESET**). Find its mass-storage partition; this example assumes the Pico appears as `/dev/sdb` with partition `/dev/sdb1`:

```bash
lsblk -o NAME,TRAN,SIZE,FSTYPE,LABEL,MOUNTPOINTS /dev/sdb
PICO_PARTITION=/dev/sdb1
test "$(lsblk -no LABEL "$PICO_PARTITION")" = RP2350 || {
  echo "That partition is not labeled RP2350; check lsblk and set PICO_PARTITION correctly." >&2
  exit 1
}
if ! findmnt -rn -S "$PICO_PARTITION" -o TARGET >/dev/null; then
  udisksctl mount -b "$PICO_PARTITION"
fi
PICO_MOUNT="$(findmnt -rn -S "$PICO_PARTITION" -o TARGET)"
test -n "$PICO_MOUNT" || {
  echo "Could not find the mounted RP2350 drive." >&2
  exit 1
}
cp build/rp2350_combined.uf2 "$PICO_MOUNT/"
sync
udisksctl unmount -b "$PICO_PARTITION"
```

Check the device with `lsblk` before proceeding and change `/dev/sdb` and `/dev/sdb1` if Linux assigned different names. Copy the UF2 to the mounted `RP2350` filesystem; **do not write it to the raw `/dev/sdb` device**. To monitor the USB-C CDC CLI, find the serial device with `ls -l /dev/serial/by-id/` and open it with a terminal program such as `picocom -b 115200 /dev/ttyACM0` (replace the device path as needed). Once gridOS is running, its `bootsel` command re-enters BOOTSEL mode for subsequent command-line updates.

## Bootloader handoff

On RP2350, `rom_chain_image()` does not jump to a raw flash address the way an RP2040 bootloader jump would.

The bootrom:

1. Searches the window you pass for a block loop / `IMAGE_DEF` in the first 4 KB.
2. Uses that window size when it programs QMI `ATRANS`, which **rolls** the stored image so it appears at runtime address `0x10000000`.

The original scaffold passed `region_size = 0` and linked the app at `0x10010000`. Size 0 is an empty search window, and a binary linked at `0x10010000` would be wrong after the roll. The bootloader now calls:

```cpp
rom_chain_image(workarea, 4096, 0x10010000, 1984 * 1024);
```

The app ELF is linked at `0x10000000` with a 1984 KB flash window. `scripts/offset_uf2.py` then stores that image at `0x10010000` so it sits after the 64 KB bootloader. The work area is 4 KB (the SDK asks for at least 3264 bytes).

## What makes gridOS different

Most tiny MCU kernels copy a single ready list and a stock shell. gridOS uses a **ready grid**:

- Each core owns a row of the grid.
- A cell has an affinity (core 0, core 1, or either) and a migratable flag.
- The local pick is a linear scan of at most 16 cells, highest priority first, with a tie that keeps the current cell running.
- A core may steal a **ready** migratable cell from the other row. It never steals a cell that is already running.

That keeps USB and the CLI on core 0, and heartbeat / fan / thermal work on core 1, without a global run-queue lock on every comparison. The SMP lock only protects the cell table during a switch or wake.

Other pieces that follow from that design:

- Cortex-M33 context switch on PendSV, with callee-saved integer and FPU registers saved every time.
- Hot switch path in SRAM (`.time_critical`).
- Static cell stacks, no kernel heap.
- WS2812 updates by DMA into PIO, not bit-banged GPIO.
- Fan speed by hardware PWM.
- `printf` / `stdio` instead of iostream.
- `trace` dumps a lock-free ring of recent switch / sleep / wake events.
- `watch` repeats a command until a key is pressed.
- `bench` measures yield and ping-pong switch cost on the board in front of you. The firmware does not ship invented cycle counts.

Default `clk_sys` is 150 MHz, the RP2350 rated speed at 1.10 V. `clock 120` is the supported way back to 120 MHz. Clocks above 150 MHz are rejected.

## Kernel design

Cells are the schedulable tasks. Each cell has its own stack, painted with `0xA5A5A5A5` so `tasks` can report high-water usage.

| Cell | Core | Role |
| :--- | :--- | :--- |
| `idle0` / `idle1` | 0 / 1 | WFE idle |
| `usb` | 0 | periodic wake so USB stays scheduled |
| `cli` | 0 | prompt, line editing, commands |
| `beat` | 1 | optional 1 Hz heartbeat counter |
| `fan` | 1 | PWM / thermal auto loop |

API surface used by the app: `cell_create`, `yield`, `sleep_ms`, mutex, semaphore.

USB CDC stays alive because the Pico SDK `stdio_usb` driver still runs `tud_task()` from its background IRQ. PendSV is lowest priority, so USB IRQs finish before a switch. The `usb` cell is a second line of defence if the CLI is busy.

A 1 ms tick wakes expired sleepers and asks both cores to reschedule. Core 0 pends PendSV directly. Core 1 is woken through the inter-core FIFO so a sleeping cell on the other core does not wait for that core to yield on its own.

Sleep is tick-assisted: a 1 ms repeating timer wakes expired sleepers and pends PendSV. `sleep_ms` marks the cell sleeping and yields.

## CLI

Prompt: `gridOS>`

- Printable characters echo as you type.
- Backspace / DEL erase the last character.
- Up / Down walk command history.
- Quoted arguments are accepted.

### Commands

| Command | What it does |
| :--- | :--- |
| `help` | List commands |
| `sysinfo` | Clock, uptime, ticks, temperature, cell count, SRAM headroom, heartbeat |
| `tasks` | Cell id, name, state, priority, affinity, core, stack used/size, switch count |
| `led` | Show colour. `led off` or `led R G B` with 0–255 channels |
| `heartbeat` | Toggle, or `heartbeat on` / `heartbeat off` |
| `fan` | Show or control the 2-wire fan (see below) |
| `clock` | Show `clk_sys`, or `clock 120` / `clock 150` |
| `bench` | `bench yield` or `bench switch` — live cycle measurements |
| `trace` | Recent kernel events |
| `watch MS CMD...` | Repeat `CMD` every `MS` milliseconds until a key is pressed |
| `reboot` | Watchdog reboot back through the bootloader |
| `bootsel` | Reboot into the UF2 BOOTSEL drive |

### `fan` subcommands

| Command | What it does |
| :--- | :--- |
| `fan` | Mode, duty, minimum duty, PWM frequency, kick time, temperature, thresholds |
| `fan on` | Full speed (after the kick-start pulse) |
| `fan off` | Stop PWM |
| `fan speed N` | Manual duty `N` percent. `0` turns the fan off. Non-zero values below the minimum are raised to the minimum |
| `fan auto` | Thermal mode from the on-chip sensor |
| `fan freq HZ` | PWM frequency, 50–25000 Hz. Default **1000 Hz** |
| `fan min N` | Minimum running duty. Default **40%** |
| `fan kick MS` | Full-speed start pulse. Default **500 ms** |
| `fan thresh ON OFF` | Auto-on / auto-off temperatures in °C. Defaults **45 / 38** |

Defaults are chosen for an older 2-wire brushless fan: those motors often need a kick to start, stall if the average voltage is too low, and many cheap 3.3 V MOSFET modules use an optocoupler that is happier near 1 kHz than at 25 kHz. All three values can be changed from the CLI while the board is running.

Auto mode uses hysteresis so the fan does not chatter around one temperature. While auto is running, duty scales from the minimum at the off threshold to 100% at the on threshold.

## Fan wiring (read this before connecting anything)

The fan is an unlabeled 2-wire part (red and black only) salvaged from an older external hard drive. On 5 V it only spins slowly, so treat it as a **12 V fan**.

**The GPIO pin must never drive the fan directly.** A GPIO can source only a few milliamps at 3.3 V. The fan needs a low-side switch.

### Parts

- Waveshare RP2350-USB-A
- The 2-wire fan (red = +, black = −)
- A **12 V DC supply** rated for more current than the fan draws. Read the fan label if it has one; if it does not, measure current on 12 V with a meter in series before you trust a supply.
- An off-the-shelf **3.3 V logic MOSFET switch module** that is a low-side switch. Recommended: a **D4184 / AOD4184** module (sometimes sold as XY-MOS). It switches fully from 3.3 V GPIO. Many of these boards do **not** include a flyback diode, so buy a diode as well.
- **Flyback diode** across the fan: a Schottky such as **1N5819** or **SS14**. Cathode (the striped end) goes to fan **+**. Anode goes to fan **−**.
- If you build the switch from discrete parts instead of a module: logic-level N-MOSFET, **100–220 Ω** gate resistor, **10 kΩ** gate pulldown to ground.
- Jumper wires. Optional: multimeter.

**Do not use a common IRF520 MOSFET module.** IRF520 is not a reliable 3.3 V logic-level part. At 3.3 V gate drive it often stays partly on, runs hot, and never gives the fan full voltage.

### Primary wiring: separate 12 V supply

Never connect 12 V to any pin on the RP2350 board. The board and the 12 V supply share **ground only**.

```
12 V supply (+) ---- fan red (+)
                       |
                    [fan motor]
                       |
fan black (−) --------+---- module OUT− / LOAD
                       |
                  flyback diode
                  cathode (stripe) to fan red
                  anode to fan black

12 V supply (−) ---- module VIN− / GND ---- RP2350 GND (P1 pin 17)
RP2350 GP10 (P1 pin 11) ---- module TRIG / SIG
module VIN+  ---- 12 V supply (+)     (many modules need this even though the fan already has +)
module OUT+  ---- fan red             (on boards that switch only the low side, OUT+ is tied to VIN+)
```

Step by step:

1. Unplug USB and the 12 V supply.
2. Connect **12 V supply (−)** to **module GND** and to **RP2350 GND**. This common ground is required. Without it the MOSFET never sees a valid 3.3 V control signal.
3. Connect **12 V supply (+)** to **fan red** and to **module VIN+** if the module has that terminal.
4. Connect **fan black** to **module OUT− / LOAD**.
5. Put the flyback diode across the fan: stripe to red, other end to black.
6. Connect **GP10** to **module TRIG**. Leave GP12, GP13, and GP16 alone.
7. Power the RP2350 from USB-C first and confirm the CLI works. Then turn on the 12 V supply.
8. At the `gridOS>` prompt, run `fan on`. The fan should kick at full speed, then stay on. `fan speed 40` should keep it spinning. `fan off` should stop it.

If the fan only twitches, raise `fan kick` or `fan min`. If it hums but will not start, try `fan freq 200` or `fan freq 1000`.

### Brief 5 V alternative

A 5 V fan can run from the board **5 V / VSYS** pin (P1 pin 18) through the same MOSFET module **only if** the fan current fits the USB budget of the port that powers the board. Measure the fan current first. Keep the flyback diode and common ground. Do not use this path for the salvaged fan: it already spun slowly on 5 V.

## What still needs a board

The firmware builds and the host tests cover scheduler policy, CLI parsing, and fan hysteresis. These still need the real Waveshare board:

- Bootloader chain into gridOS over USB CDC
- Dual-core switching, USB serial under load, and `bench` numbers
- WS2812 colours
- Fan start, minimum duty, and auto mode on the actual 12 V wiring
- `clock 120` / `clock 150` with the serial port still attached
