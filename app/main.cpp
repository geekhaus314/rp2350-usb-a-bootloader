#include "gridos/board.h"
#include "gridos/cli.h"
#include "gridos/config.h"
#include "gridos/kernel.h"
#include "pico/stdlib.h"

namespace {
alignas(8) uint32_t g_usb_stack[384];
alignas(8) uint32_t g_cli_stack[1024];
alignas(8) uint32_t g_heartbeat_stack[384];
alignas(8) uint32_t g_fan_stack[512];
}

int main() {
    gridos::board_set_clock_khz(gridos::config::kDefaultSysKhz);
    stdio_init_all();
    sleep_ms(1500);

    gridos::kernel_init();
    gridos::board_init();
    gridos::fan_init();
    gridos::cli_init();

    gridos::cell_create("usb", gridos::usb_pump_run, nullptr, g_usb_stack, 384, 1, 0, false);
    gridos::cell_create("cli", gridos::cli_run, nullptr, g_cli_stack, 1024, 3, 0, false);
    gridos::cell_create("beat", gridos::heartbeat_run, nullptr, g_heartbeat_stack, 384, 5, 1, false);
    gridos::cell_create("fan", gridos::fan_run, nullptr, g_fan_stack, 512, 4, 1, false);

    gridos::kernel_start();
}
