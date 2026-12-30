#pragma once

#include <stddef.h>

namespace gridos {

constexpr int kCliMaxArgs = 8;
constexpr int kCliMaxLine = 96;
constexpr int kCliHistory = 8;

struct CliLine {
    char data[kCliMaxLine];
    int len;
    int cursor;
};

void cli_line_clear(CliLine* line);
// Returns true when Enter completed a line. Handles backspace and ignores CR.
bool cli_line_feed(CliLine* line, char ch);

struct CliHistory {
    char slot[kCliHistory][kCliMaxLine];
    int count;
    int browse;  // -1 = editing live line
    char live[kCliMaxLine];
};

void cli_history_reset(CliHistory* hist);
void cli_history_push(CliHistory* hist, const char* line);
// dir = -1 older, +1 newer. Writes the recalled line into `out`.
bool cli_history_move(CliHistory* hist, int dir, const char* current, char* out, int out_sz);

// Split in place. Supports single and double quotes. Returns argc.
int cli_parse(char* line, char** argv, int max_args);

bool cli_parse_u32(const char* text, unsigned* out);
bool cli_parse_i32(const char* text, int* out);

}  // namespace gridos
