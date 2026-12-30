#include "gridos/cli_parse.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

namespace gridos {

void cli_line_clear(CliLine* line) {
    line->len = 0;
    line->cursor = 0;
    line->data[0] = '\0';
}

bool cli_line_feed(CliLine* line, char ch) {
    if (ch == '\r') {
        return false;
    }
    if (ch == '\n') {
        line->data[line->len] = '\0';
        return true;
    }
    if (ch == '\b' || ch == 0x7F) {
        if (line->len > 0) {
            line->len -= 1;
            line->cursor = line->len;
            line->data[line->len] = '\0';
        }
        return false;
    }
    if (ch < 32 || ch > 126) {
        return false;
    }
    if (line->len + 1 >= kCliMaxLine) {
        return false;
    }
    line->data[line->len++] = ch;
    line->cursor = line->len;
    line->data[line->len] = '\0';
    return false;
}

void cli_history_reset(CliHistory* hist) {
    hist->count = 0;
    hist->browse = -1;
    hist->live[0] = '\0';
    for (int i = 0; i < kCliHistory; ++i) {
        hist->slot[i][0] = '\0';
    }
}

void cli_history_push(CliHistory* hist, const char* line) {
    if (line == nullptr || line[0] == '\0') {
        return;
    }
    if (hist->count > 0 && strncmp(hist->slot[hist->count - 1], line, kCliMaxLine) == 0) {
        hist->browse = -1;
        return;
    }
    if (hist->count < kCliHistory) {
        strncpy(hist->slot[hist->count], line, kCliMaxLine - 1);
        hist->slot[hist->count][kCliMaxLine - 1] = '\0';
        hist->count += 1;
    } else {
        for (int i = 1; i < kCliHistory; ++i) {
            memcpy(hist->slot[i - 1], hist->slot[i], kCliMaxLine);
        }
        strncpy(hist->slot[kCliHistory - 1], line, kCliMaxLine - 1);
        hist->slot[kCliHistory - 1][kCliMaxLine - 1] = '\0';
    }
    hist->browse = -1;
}

bool cli_history_move(CliHistory* hist, int dir, const char* current, char* out, int out_sz) {
    if (hist->count == 0 || out_sz <= 0) {
        return false;
    }
    if (hist->browse < 0) {
        strncpy(hist->live, current ? current : "", kCliMaxLine - 1);
        hist->live[kCliMaxLine - 1] = '\0';
        hist->browse = hist->count;
    }
    int next = hist->browse + dir;
    if (next < 0) {
        next = 0;
    }
    if (next > hist->count) {
        next = hist->count;
    }
    hist->browse = next;
    const char* src = (next == hist->count) ? hist->live : hist->slot[next];
    strncpy(out, src, static_cast<size_t>(out_sz - 1));
    out[out_sz - 1] = '\0';
    return true;
}

int cli_parse(char* line, char** argv, int max_args) {
    int argc = 0;
    char* p = line;
    while (*p && argc < max_args) {
        while (*p && isspace(static_cast<unsigned char>(*p))) {
            ++p;
        }
        if (*p == '\0') {
            break;
        }
        if (*p == '"' || *p == '\'') {
            char quote = *p++;
            argv[argc++] = p;
            while (*p && *p != quote) {
                ++p;
            }
            if (*p == quote) {
                *p++ = '\0';
            }
        } else {
            argv[argc++] = p;
            while (*p && !isspace(static_cast<unsigned char>(*p))) {
                ++p;
            }
            if (*p) {
                *p++ = '\0';
            }
        }
    }
    return argc;
}

bool cli_parse_u32(const char* text, unsigned* out) {
    if (text == nullptr || *text == '\0') {
        return false;
    }
    char* end = nullptr;
    unsigned long value = strtoul(text, &end, 0);
    if (end == text || *end != '\0') {
        return false;
    }
    *out = static_cast<unsigned>(value);
    return true;
}

bool cli_parse_i32(const char* text, int* out) {
    if (text == nullptr || *text == '\0') {
        return false;
    }
    char* end = nullptr;
    long value = strtol(text, &end, 0);
    if (end == text || *end != '\0') {
        return false;
    }
    *out = static_cast<int>(value);
    return true;
}

}  // namespace gridos
