#include "gridos/fan_policy.h"

#include <cstdio>

using namespace gridos;

static int g_fails = 0;

static void expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        g_fails += 1;
    }
}

int main() {
    expect(fan_clamp_duty(0, 40) == 0, "zero stays off");
    expect(fan_clamp_duty(10, 40) == 40, "raise to minimum");
    expect(fan_clamp_duty(80, 40) == 80, "keep mid duty");
    expect(fan_clamp_duty(120, 40) == 100, "cap at 100");

    FanAutoConfig cfg{45.0f, 38.0f, 40, 100};
    FanAutoState state{false};
    expect(!fan_auto_update(&state, 40.0f, cfg), "stays off below on threshold");
    expect(fan_auto_update(&state, 45.0f, cfg), "turns on at on threshold");
    expect(fan_auto_update(&state, 40.0f, cfg), "hysteresis keeps running");
    expect(!fan_auto_update(&state, 38.0f, cfg), "turns off at off threshold");

    state.running = true;
    expect(fan_auto_duty(38.0f, state, cfg) == 40, "auto min duty");
    expect(fan_auto_duty(45.0f, state, cfg) == 100, "auto max duty");
    state.running = false;
    expect(fan_auto_duty(50.0f, state, cfg) == 0, "auto off duty");

    if (g_fails) {
        std::fprintf(stderr, "%d fan tests failed\n", g_fails);
        return 1;
    }
    std::puts("fan ok");
    return 0;
}
