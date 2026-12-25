#include <cstdint>
#include "pico/stdlib.h"
#include "pico/bootrom.h"
#include "hardware/clocks.h"

namespace {
    constexpr uint32_t kSysClockKhz = 120000;
    constexpr uintptr_t kAppFlashStart = 0x10010000; // XIP_BASE + 64 KB
}

int main() {
    set_sys_clock_khz(kSysClockKhz, true);
    stdio_init_all();

    // Minimal boot delay to verify the bootloader runs before handoff
    sleep_ms(500);

    // Work area buffer in RAM required by the RP2350 bootrom chainer
    alignas(4) uint8_t workarea[4 * 1024];

    // Check/deinit stdio before handing off to the app
    stdio_deinit_all();

    int rc = rom_chain_image(workarea, sizeof(workarea), kAppFlashStart, 0);

    // If we reach here, no valid bootable image was found at kAppFlashStart
    (void)rc;
    stdio_init_all();
    while (true) {
        printf("Bootloader: rom_chain_image failed (rc=%d)\n", rc);
        sleep_ms(1000);
    }
}
