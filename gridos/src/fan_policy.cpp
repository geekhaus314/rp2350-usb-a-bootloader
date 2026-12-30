#include "gridos/fan_policy.h"

namespace gridos {

uint8_t fan_clamp_duty(uint8_t requested, uint8_t min_duty) {
    if (requested == 0) {
        return 0;
    }
    if (min_duty > 100) {
        min_duty = 100;
    }
    if (requested < min_duty) {
        requested = min_duty;
    }
    if (requested > 100) {
        requested = 100;
    }
    return requested;
}

bool fan_auto_update(FanAutoState* state, float temp_c, const FanAutoConfig& cfg) {
    if (!state->running && temp_c >= cfg.on_c) {
        state->running = true;
    } else if (state->running && temp_c <= cfg.off_c) {
        state->running = false;
    }
    return state->running;
}

uint8_t fan_auto_duty(float temp_c, const FanAutoState& state, const FanAutoConfig& cfg) {
    if (!state.running) {
        return 0;
    }
    uint8_t min_duty = cfg.min_duty == 0 ? 1 : cfg.min_duty;
    uint8_t max_duty = cfg.max_duty == 0 ? 100 : cfg.max_duty;
    if (max_duty < min_duty) {
        max_duty = min_duty;
    }
    if (temp_c <= cfg.off_c) {
        return min_duty;
    }
    if (temp_c >= cfg.on_c) {
        float span = cfg.on_c - cfg.off_c;
        if (span < 0.5f) {
            return max_duty;
        }
        float t = (temp_c - cfg.off_c) / span;
        if (t > 1.0f) {
            t = 1.0f;
        }
        float duty = static_cast<float>(min_duty) + t * static_cast<float>(max_duty - min_duty);
        if (duty > 100.0f) {
            duty = 100.0f;
        }
        return static_cast<uint8_t>(duty + 0.5f);
    }
    return min_duty;
}

}  // namespace gridos
