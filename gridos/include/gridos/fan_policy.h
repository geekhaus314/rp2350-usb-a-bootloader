#pragma once

#include <stdint.h>

namespace gridos {

struct FanAutoConfig {
    float on_c;
    float off_c;
    uint8_t min_duty;
    uint8_t max_duty;
};

struct FanAutoState {
    bool running;
};

// 0 stays 0. Any non-zero request is raised to min_duty and capped at 100.
uint8_t fan_clamp_duty(uint8_t requested, uint8_t min_duty);

// Hysteresis latch: turn on at on_c, off at off_c. off_c must be < on_c.
bool fan_auto_update(FanAutoState* state, float temp_c, const FanAutoConfig& cfg);

// Linear map from off_c..on_c onto min_duty..max_duty while running.
uint8_t fan_auto_duty(float temp_c, const FanAutoState& state, const FanAutoConfig& cfg);

}  // namespace gridos
