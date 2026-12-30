#include "gridos/cli_parse.h"

#include <cstdio>
#include <string.h>

using namespace gridos;

static int g_fails = 0;

static void expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        g_fails += 1;
    }
}

int main() {
    CliLine line;
    cli_line_clear(&line);
    expect(!cli_line_feed(&line, 'l'), "partial");
    expect(!cli_line_feed(&line, 'e'), "partial");
    expect(!cli_line_feed(&line, 'd'), "partial");
    expect(!cli_line_feed(&line, '\b'), "backspace");
    expect(line.len == 2, "backspace shrinks");
    expect(!cli_line_feed(&line, 'd'), "retype");
    expect(cli_line_feed(&line, '\n'), "enter completes");
    expect(strcmp(line.data, "led") == 0, "line contents");

    char buf[] = "fan speed 40";
    char* argv[kCliMaxArgs];
    int argc = cli_parse(buf, argv, kCliMaxArgs);
    expect(argc == 3, "argc 3");
    expect(strcmp(argv[0], "fan") == 0, "argv0");
    expect(strcmp(argv[2], "40") == 0, "argv2");

    char quoted[] = "watch 500 \"sysinfo\"";
    argc = cli_parse(quoted, argv, kCliMaxArgs);
    expect(argc == 3, "quoted argc");
    expect(strcmp(argv[2], "sysinfo") == 0, "quoted arg");

    unsigned value = 0;
    expect(cli_parse_u32("150", &value) && value == 150, "parse decimal");
    expect(cli_parse_u32("0x10", &value) && value == 16, "parse hex");
    expect(!cli_parse_u32("12x", &value), "reject junk");

    CliHistory hist;
    cli_history_reset(&hist);
    cli_history_push(&hist, "help");
    cli_history_push(&hist, "tasks");
    char out[kCliMaxLine];
    expect(cli_history_move(&hist, -1, "", out, kCliMaxLine), "history up");
    expect(strcmp(out, "tasks") == 0, "latest history");
    expect(cli_history_move(&hist, -1, "", out, kCliMaxLine), "history older");
    expect(strcmp(out, "help") == 0, "older history");

    if (g_fails) {
        std::fprintf(stderr, "%d cli tests failed\n", g_fails);
        return 1;
    }
    std::puts("cli ok");
    return 0;
}
