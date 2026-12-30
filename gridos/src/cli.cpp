#include "gridos/cli.h"

#include <stdio.h>
#include <string.h>

#include "gridos/board.h"
#include "gridos/cli_parse.h"
#include "gridos/config.h"
#include "gridos/kernel.h"
#include "hardware/clocks.h"
#include "hardware/structs/sio.h"
#include "hardware/watchdog.h"
#include "pico/bootrom.h"
#include "pico/stdlib.h"

extern char __StackLimit;
extern char __bss_end__;
extern char __HeapLimit;

namespace gridos {
namespace {

Mutex g_console;
bool g_watch_stop = false;

void print_prompt() {
    console_printf("gridOS> ");
}

void redraw_line(const CliLine& line) {
    console_printf("\rgridOS> %s\x1b[K", line.data);
}

void cmd_help(int, char**) {
    console_printf(
        "gridOS commands\n"
        "  help                         this list\n"
        "  sysinfo                      clock, uptime, memory, temperature\n"
        "  tasks                        cells, state, core, stack usage\n"
        "  led off | led R G B          WS2812 on GP16, 0-255\n"
        "  heartbeat [on|off]           toggle the background heartbeat cell\n"
        "  fan                          show fan state\n"
        "  fan on|off|auto              manual full, stop, or thermal auto\n"
        "  fan speed N                  duty percent 1-100 (0 = off)\n"
        "  fan freq HZ                  PWM frequency, default 1000\n"
        "  fan min N                    minimum running duty percent\n"
        "  fan kick MS                  start pulse length\n"
        "  fan thresh ON OFF            auto on/off temperatures in C\n"
        "  clock [120|150]              show or set clk_sys in MHz\n"
        "  bench [switch|yield]         measure context-switch cost\n"
        "  trace                        dump recent kernel events\n"
        "  watch MS CMD...              repeat a command until a key is pressed\n"
        "  reboot                       watchdog reboot\n"
        "  bootsel                      reboot into UF2 BOOTSEL\n");
}

void cmd_sysinfo(int, char**) {
    uint32_t heap_free = static_cast<uint32_t>(&__StackLimit - &__bss_end__);
    console_printf("gridOS on Waveshare RP2350-USB-A\n");
    console_printf("  clk_sys     %u kHz\n", board_clock_khz());
    console_printf("  uptime      %llu ms\n", static_cast<unsigned long long>(uptime_us() / 1000u));
    console_printf("  ticks       %u\n", ticks());
    console_printf("  temp        %.1f C\n", board_temp_c());
    console_printf("  cells       %d\n", cell_count());
    console_printf("  sram free   %u bytes (to stack limit, heap unused)\n", heap_free);
    console_printf("  heartbeat   %s  count=%u\n",
                   heartbeat_enabled() ? "on" : "off", heartbeat_count());
}

void cmd_tasks(int, char**) {
    console_printf("id  name         state  pri  aff  core  stack        sw\n");
    for (int i = 0; i < cell_count(); ++i) {
        CellInfo info;
        if (!cell_info(i, &info)) {
            continue;
        }
        console_printf("%-3u %-12s %-6s %-4u %-4d %-5d %5u/%-5u %u\n",
                       info.id, info.name, cell_state_name(info.state), info.priority,
                       info.affinity, info.running_on, info.stack_used, info.stack_size,
                       info.switches);
    }
}

void cmd_led(int argc, char** argv) {
    if (argc < 2) {
        uint8_t r, g, b;
        led_get_rgb(&r, &g, &b);
        console_printf("led %u %u %u\n", r, g, b);
        return;
    }
    if (strcmp(argv[1], "off") == 0) {
        led_off();
        console_printf("led off\n");
        return;
    }
    if (argc < 4) {
        console_printf("usage: led off | led R G B\n");
        return;
    }
    unsigned r, g, b;
    if (!cli_parse_u32(argv[1], &r) || !cli_parse_u32(argv[2], &g) || !cli_parse_u32(argv[3], &b) ||
        r > 255 || g > 255 || b > 255) {
        console_printf("led values must be 0-255\n");
        return;
    }
    led_set_rgb(static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b));
    console_printf("led %u %u %u\n", r, g, b);
}

void cmd_heartbeat(int argc, char** argv) {
    if (argc >= 2) {
        if (strcmp(argv[1], "on") == 0) {
            heartbeat_set_enabled(true);
        } else if (strcmp(argv[1], "off") == 0) {
            heartbeat_set_enabled(false);
        } else {
            console_printf("usage: heartbeat [on|off]\n");
            return;
        }
    } else {
        heartbeat_set_enabled(!heartbeat_enabled());
    }
    console_printf("heartbeat %s\n", heartbeat_enabled() ? "on" : "off");
}

void print_fan() {
    FanStatus s = fan_status();
    const char* mode = s.mode == FanMode::Off ? "off" : s.mode == FanMode::Auto ? "auto" : "manual";
    console_printf("fan %s  duty=%u%%  min=%u%%  pwm=%u Hz  kick=%u ms\n",
                   mode, s.duty, s.min_duty, s.pwm_hz, s.kick_ms);
    console_printf("  temp=%.1f C  auto on=%.1f off=%.1f  pin=GP%u\n",
                   s.temp_c, s.auto_on_c, s.auto_off_c, config::kFanPin);
}

void cmd_fan(int argc, char** argv) {
    if (argc < 2) {
        print_fan();
        return;
    }
    if (strcmp(argv[1], "on") == 0) {
        fan_set_duty(100);
    } else if (strcmp(argv[1], "off") == 0) {
        fan_set_mode(FanMode::Off);
    } else if (strcmp(argv[1], "auto") == 0) {
        fan_set_mode(FanMode::Auto);
    } else if (strcmp(argv[1], "speed") == 0 && argc >= 3) {
        unsigned duty;
        if (!cli_parse_u32(argv[2], &duty) || duty > 100) {
            console_printf("speed must be 0-100\n");
            return;
        }
        fan_set_duty(static_cast<uint8_t>(duty));
    } else if (strcmp(argv[1], "freq") == 0 && argc >= 3) {
        unsigned hz;
        if (!cli_parse_u32(argv[2], &hz)) {
            console_printf("freq must be Hz\n");
            return;
        }
        fan_set_pwm_hz(hz);
    } else if (strcmp(argv[1], "min") == 0 && argc >= 3) {
        unsigned duty;
        if (!cli_parse_u32(argv[2], &duty) || duty > 100) {
            console_printf("min must be 0-100\n");
            return;
        }
        fan_set_min_duty(static_cast<uint8_t>(duty));
    } else if (strcmp(argv[1], "kick") == 0 && argc >= 3) {
        unsigned ms;
        if (!cli_parse_u32(argv[2], &ms)) {
            console_printf("kick must be milliseconds\n");
            return;
        }
        fan_set_kick_ms(ms);
    } else if (strcmp(argv[1], "thresh") == 0 && argc >= 4) {
        int on_c, off_c;
        if (!cli_parse_i32(argv[2], &on_c) || !cli_parse_i32(argv[3], &off_c)) {
            console_printf("thresh needs two integers\n");
            return;
        }
        fan_set_auto_thresholds(static_cast<float>(on_c), static_cast<float>(off_c));
    } else {
        console_printf("usage: fan [on|off|auto|speed N|freq HZ|min N|kick MS|thresh ON OFF]\n");
        return;
    }
    print_fan();
}

void cmd_clock(int argc, char** argv) {
    if (argc < 2) {
        console_printf("clk_sys %u kHz  (supported: 120000 150000)\n", board_clock_khz());
        return;
    }
    unsigned mhz_or_khz;
    if (!cli_parse_u32(argv[1], &mhz_or_khz)) {
        console_printf("usage: clock [120|150]\n");
        return;
    }
    uint32_t khz = mhz_or_khz <= 150 ? mhz_or_khz * 1000u : mhz_or_khz;
    if (!board_set_clock_khz(khz)) {
        console_printf("clock must be 120 or 150 (MHz), within the 150 MHz rating\n");
        return;
    }
    console_printf("clk_sys %u kHz\n", board_clock_khz());
}

Semaphore g_bench_sem;
volatile uint32_t g_bench_left = 0;
volatile uint32_t g_bench_cycles = 0;

void bench_peer(void*) {
    while (true) {
        sem_acquire(&g_bench_sem);
        if (g_bench_left > 0) {
            g_bench_left -= 1;
        }
        sem_release(&g_bench_sem);
    }
}

void cmd_bench(int argc, char** argv) {
    const char* mode = argc >= 2 ? argv[1] : "switch";
    constexpr uint32_t kIters = 2000;
    if (strcmp(mode, "yield") == 0) {
        uint32_t start = cycles();
        for (uint32_t i = 0; i < kIters; ++i) {
            yield();
        }
        uint32_t delta = cycles() - start;
        console_printf("bench yield: %u iterations, %u cycles, %u cycles/yield\n",
                       kIters, delta, delta / kIters);
        return;
    }

    alignas(8) static uint32_t peer_stack[256];
    static int peer_id = -1;
    sem_init(&g_bench_sem, 0);
    g_bench_left = kIters;
    if (peer_id < 0) {
        peer_id = cell_create("bench", bench_peer, nullptr, peer_stack, 256, 2, current_core(), false);
    }
    if (peer_id < 0) {
        console_printf("bench: no free cell slot\n");
        return;
    }
    uint32_t start = cycles();
    for (uint32_t i = 0; i < kIters; ++i) {
        sem_release(&g_bench_sem);
        sem_acquire(&g_bench_sem);
    }
    g_bench_cycles = cycles() - start;
    console_printf("bench switch: %u ping-pong pairs, %u cycles, %u cycles/pair\n",
                   kIters, g_bench_cycles, g_bench_cycles / kIters);
    console_printf("  measured on this boot at %u kHz; not a datasheet number\n", board_clock_khz());
}

void cmd_trace(int, char**) {
    TraceEvent events[config::kTraceDepth];
    int n = trace_copy(events, config::kTraceDepth);
    console_printf("trace %d events\n", n);
    for (int i = 0; i < n; ++i) {
        const char* kind = "?";
        switch (events[i].kind) {
            case TraceKind::Switch: kind = "switch"; break;
            case TraceKind::Wake: kind = "wake"; break;
            case TraceKind::Sleep: kind = "sleep"; break;
            case TraceKind::Block: kind = "block"; break;
            case TraceKind::Kick: kind = "kick"; break;
        }
        console_printf("  t=%u c=%u %s %u -> %u\n",
                       events[i].tick, events[i].core, kind, events[i].from_id, events[i].to_id);
    }
}

void dispatch(int argc, char** argv);

void cmd_watch(int argc, char** argv) {
    if (argc < 3) {
        console_printf("usage: watch MS CMD...\n");
        return;
    }
    unsigned period;
    if (!cli_parse_u32(argv[1], &period) || period < 50) {
        console_printf("watch period must be >= 50 ms\n");
        return;
    }
    g_watch_stop = false;
    console_printf("watching; press any key to stop\n");
    while (!g_watch_stop) {
        dispatch(argc - 2, argv + 2);
        uint32_t waited = 0;
        while (waited < period) {
            int ch = console_getchar_timeout_us(1000);
            if (ch >= 0) {
                g_watch_stop = true;
                break;
            }
            waited += 1;
            sleep_ms(1);
        }
    }
}

void cmd_reboot(int, char**) {
    console_printf("rebooting\n");
    sleep_ms(50);
    watchdog_reboot(0, 0, 0);
}

void cmd_bootsel(int, char**) {
    console_printf("rebooting to BOOTSEL\n");
    sleep_ms(50);
    reset_usb_boot(0, 0);
}

struct Command {
    const char* name;
    void (*fn)(int, char**);
};

const Command kCommands[] = {
    {"help", cmd_help},
    {"sysinfo", cmd_sysinfo},
    {"tasks", cmd_tasks},
    {"led", cmd_led},
    {"heartbeat", cmd_heartbeat},
    {"fan", cmd_fan},
    {"clock", cmd_clock},
    {"bench", cmd_bench},
    {"trace", cmd_trace},
    {"watch", cmd_watch},
    {"reboot", cmd_reboot},
    {"bootsel", cmd_bootsel},
};

void dispatch(int argc, char** argv) {
    if (argc <= 0) {
        return;
    }
    for (const Command& cmd : kCommands) {
        if (strcmp(argv[0], cmd.name) == 0) {
            cmd.fn(argc, argv);
            return;
        }
    }
    console_printf("unknown command '%s'  (help)\n", argv[0]);
}

int read_byte() {
    while (true) {
        int ch = console_getchar_timeout_us(2000);
        if (ch >= 0) {
            return ch;
        }
        sleep_ms(1);
    }
}

}  // namespace

void cli_init() {
    mutex_init(&g_console);
}

void usb_pump_run(void*) {
    // SDK stdio USB already runs tud_task from a background IRQ. This cell
    // keeps a thread-context heartbeat so USB stays live if the CLI is busy.
    while (true) {
        sleep_ms(5);
    }
}

void heartbeat_run(void*) {
    while (true) {
        heartbeat_tick();
        sleep_ms(1000);
    }
}

void fan_run(void*) {
    while (true) {
        fan_tick();
        sleep_ms(200);
    }
}

void cli_run(void*) {
    console_printf("\n");
    console_printf("+--------------------------------------+\n");
    console_printf("| gridOS                               |\n");
    console_printf("| dual-core ready-grid scheduler       |\n");
    console_printf("| Waveshare RP2350-USB-A               |\n");
    console_printf("+--------------------------------------+\n");
    console_printf("clk_sys %u kHz   type help\n", board_clock_khz());

    CliLine line;
    CliHistory hist;
    cli_line_clear(&line);
    cli_history_reset(&hist);
    print_prompt();

    while (true) {
        int ch = read_byte();
        if (ch == 0x1b) {
            int b1 = read_byte();
            int b2 = read_byte();
            if (b1 == '[' && (b2 == 'A' || b2 == 'B')) {
                char recalled[kCliMaxLine];
                if (cli_history_move(&hist, b2 == 'A' ? -1 : 1, line.data, recalled, kCliMaxLine)) {
                    strncpy(line.data, recalled, kCliMaxLine - 1);
                    line.len = static_cast<int>(strlen(line.data));
                    line.cursor = line.len;
                    redraw_line(line);
                }
            }
            continue;
        }
        if (ch == '\b' || ch == 0x7F) {
            cli_line_feed(&line, static_cast<char>(ch));
            redraw_line(line);
            continue;
        }
        if (cli_line_feed(&line, static_cast<char>(ch))) {
            console_printf("\n");
            char work[kCliMaxLine];
            strncpy(work, line.data, kCliMaxLine);
            cli_history_push(&hist, line.data);
            char* argv[kCliMaxArgs];
            int argc = cli_parse(work, argv, kCliMaxArgs);
            mutex_lock(&g_console);
            dispatch(argc, argv);
            mutex_unlock(&g_console);
            cli_line_clear(&line);
            print_prompt();
            continue;
        }
        if (ch >= 32 && ch < 127) {
            console_printf("%c", ch);
        }
    }
}

}  // namespace gridos
