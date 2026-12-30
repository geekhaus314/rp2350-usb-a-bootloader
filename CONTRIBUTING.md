# Contributing

1. Fork the repository and create a feature branch.
2. Point `PICO_SDK_PATH` at Pico SDK 2.x and run `./scripts/setup_linker.sh`.
3. Build firmware (`cmake -B build -G Ninja && cmake --build build`) and host tests (`cmake -S tests -B build-host && cmake --build build-host && ctest --test-dir build-host`) before opening a PR.
4. Respect hardware limits:
   - Keep `rp2350_bootloader` within **64 KB** at storage `0x10000000`.
   - Keep `rp2350_app` within **1,984 KB**. The app is linked at runtime `0x10000000` and stored at `0x10010000`.
   - Reserve `GP12` (D+) and `GP13` (D-) for PIO-USB and `GP16` for the onboard WS2812 LED.
   - Change the fan GPIO only in `gridos/include/gridos/config.h`.
5. Submit a pull request describing the change and how it was tested on hardware.
