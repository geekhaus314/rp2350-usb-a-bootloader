#include <iostream>
#include "pico/stdlib.h"
#include "hardware/clocks.h"

namespace {
    constexpr uint32_t kSysClockKhz = 120000; // 120 MHz for PIO-USB compatibility
    constexpr uint kPioUsbDpPin = 12;         // GP12 (D+)
    constexpr uint kPioUsbDmPin = 13;         // GP13 (D-)
}

int main() {
    set_sys_clock_khz(kSysClockKhz, true);
    stdio_init_all();

    // Give host a moment to enumerate USB-C serial
    sleep_ms(2000);

    std::cout << "Waveshare RP2350-USB-A online @ "
              << clock_get_hz(clk_sys) / 1000000 << " MHz\n";
    std::cout << "PIO-USB reserved pins -> D+: GP" << kPioUsbDpPin
              << ", D-: GP" << kPioUsbDmPin << "\n";

    uint32_t tick = 0;
    while (true) {
        std::cout << "heartbeat: " << tick++ << std::endl;
        sleep_ms(1000);
    }
}
