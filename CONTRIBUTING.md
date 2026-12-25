# Contributing

1. Fork the repository and create a feature branch.
2. Run `./scripts/setup_linker.sh` with `PICO_SDK_PATH` pointing to Pico SDK 2.x.
3. Build both targets (`cmake -B build -G Ninja && cmake --build build`) before opening a PR.
4. Respect hardware limits:
   - Keep `rp2350_bootloader` within **64 KB** (`0x10000000`).
   - Keep `rp2350_app` within **1,984 KB** (`0x10010000`).
   - Reserve `GP12` (D+) and `GP13` (D-) for PIO-USB and `GP16` for the onboard WS2812 LED.
5. Submit a pull request describing the change and how it was tested on hardware.
