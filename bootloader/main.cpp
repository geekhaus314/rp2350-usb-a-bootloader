#include <cstdint>
#include <cstdio>
#include "pico/stdlib.h"
#include "pico/bootrom.h"
#include "hardware/clocks.h"

namespace {
constexpr uint32_t kSysClockKhz = 150000;
constexpr uintptr_t kAppStoreBase = 0x10010000;          // physical flash after 64 KiB bootloader
constexpr uint32_t kAppWindowBytes = 1984u * 1024u;      // remainder of the 2 MiB device
constexpr uint32_t kChainWorkareaBytes = 4096;           // SDK requires >= 3264, word aligned
}

int main() {
    set_sys_clock_khz(kSysClockKhz, true);
    stdio_init_all();

    // Short pause so a USB serial monitor can attach if the chain later fails.
    sleep_ms(200);

    alignas(4) uint8_t workarea[kChainWorkareaBytes];

    stdio_deinit_all();

    // region_size must be the real window. The bootrom searches the first 4 KiB
    // of that window for IMAGE_DEF, then rolls QMI ATRANS so the stored image
    // appears at runtime address 0x10000000. Size 0 is an empty window.
    int rc = rom_chain_image(workarea, sizeof(workarea), kAppStoreBase, kAppWindowBytes);

    (void)rc;
    stdio_init_all();
    while (true) {
        printf("gridOS bootloader: rom_chain_image failed (rc=%d)\n", rc);
        sleep_ms(1000);
    }
}
