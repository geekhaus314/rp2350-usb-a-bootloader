#pragma once

#include <stdint.h>

namespace gridos {

void board_init();
void led_set_rgb(uint8_t r, uint8_t g, uint8_t b);
void led_off();
void led_get_rgb(uint8_t* r, uint8_t* g, uint8_t* b);

enum class FanMode : uint8_t { Off, Manual, Auto };

struct FanStatus {
    FanMode mode;
    uint8_t duty;
    uint8_t min_duty;
    uint32_t pwm_hz;
    uint32_t kick_ms;
    float temp_c;
    float auto_on_c;
    float auto_off_c;
    bool spinning;
};

void fan_init();
void fan_set_mode(FanMode mode);
void fan_set_duty(uint8_t percent);
void fan_set_pwm_hz(uint32_t hz);
void fan_set_min_duty(uint8_t percent);
void fan_set_kick_ms(uint32_t ms);
void fan_set_auto_thresholds(float on_c, float off_c);
void fan_tick();  // called from the fan cell
FanStatus fan_status();

float board_temp_c();
bool board_set_clock_khz(uint32_t khz);
uint32_t board_clock_khz();

void heartbeat_set_enabled(bool enabled);
bool heartbeat_enabled();
uint32_t heartbeat_count();
void heartbeat_tick();

}  // namespace gridos
