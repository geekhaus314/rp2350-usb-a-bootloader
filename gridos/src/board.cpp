#include "gridos/board.h"

#include "gridos/config.h"
#include "gridos/fan_policy.h"
#include "hardware/adc.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/pio.h"
#include "hardware/pwm.h"
#include "hardware/sync.h"
#include "pico/stdlib.h"
#include "ws2812.pio.h"

namespace gridos {
namespace {

PIO g_led_pio = pio0;
uint g_led_sm = 0;
uint g_led_offset = 0;
int g_led_dma = -1;
uint32_t g_led_grb = 0;
uint8_t g_led_r = 0, g_led_g = 0, g_led_b = 0;

uint g_fan_slice = 0;
uint g_fan_chan = 0;
FanMode g_fan_mode = FanMode::Off;
uint8_t g_fan_duty = 0;
uint8_t g_fan_min = config::kFanMinDutyDefault;
uint32_t g_fan_hz = config::kFanPwmHzDefault;
uint32_t g_fan_kick_ms = config::kFanKickMsDefault;
FanAutoConfig g_auto_cfg{config::kFanAutoOnCDefault, config::kFanAutoOffCDefault,
                         config::kFanMinDutyDefault, 100};
FanAutoState g_auto_state{false};
absolute_time_t g_kick_until;
bool g_kicking = false;
bool g_spinning = false;

volatile bool g_heartbeat_on = true;
volatile uint32_t g_heartbeat_count = 0;
bool g_board_ready = false;
spin_lock_t* g_adc_lock = nullptr;

void led_program_clock() {
    int cycles_per_bit = ws2812_T1 + ws2812_T2 + ws2812_T3;
    float div = static_cast<float>(clock_get_hz(clk_sys)) / (800000.0f * cycles_per_bit);
    pio_sm_set_clkdiv(g_led_pio, g_led_sm, div);
}

void led_push() {
    g_led_grb = (static_cast<uint32_t>(g_led_g) << 24) |
                (static_cast<uint32_t>(g_led_r) << 16) |
                (static_cast<uint32_t>(g_led_b) << 8);
    dma_channel_set_read_addr(g_led_dma, &g_led_grb, true);
    dma_channel_wait_for_finish_blocking(g_led_dma);
    busy_wait_us(80);  // WS2812 latch needs a >50 us low period
}

void fan_apply_pwm_hw(uint8_t duty) {
    uint32_t sys = clock_get_hz(clk_sys);
    uint32_t hz = g_fan_hz;
    if (hz < config::kFanPwmHzMin) {
        hz = config::kFanPwmHzMin;
    }
    // Choose wrap near 1000 counts so duty has 0.1% style resolution.
    uint32_t wrap = 999;
    float div = static_cast<float>(sys) / (static_cast<float>(hz) * static_cast<float>(wrap + 1));
    if (div < 1.0f) {
        div = 1.0f;
        wrap = sys / hz;
        if (wrap > 0) {
            wrap -= 1;
        }
        if (wrap > 65535) {
            wrap = 65535;
        }
    } else if (div > 255.0f) {
        div = 255.0f;
        wrap = sys / (hz * 255);
        if (wrap > 0) {
            wrap -= 1;
        }
    }
    pwm_set_clkdiv(g_fan_slice, div);
    pwm_set_wrap(g_fan_slice, static_cast<uint16_t>(wrap));
    uint32_t level = (static_cast<uint32_t>(duty) * (wrap + 1)) / 100u;
    pwm_set_chan_level(g_fan_slice, g_fan_chan, static_cast<uint16_t>(level));
    pwm_set_enabled(g_fan_slice, true);
}

void fan_drive(uint8_t duty) {
    if (duty == 0) {
        g_kicking = false;
        g_spinning = false;
        fan_apply_pwm_hw(0);
        g_fan_duty = 0;
        return;
    }
    if (!g_spinning) {
        g_kicking = true;
        g_kick_until = make_timeout_time_ms(g_fan_kick_ms);
        fan_apply_pwm_hw(100);
        g_spinning = true;
        g_fan_duty = duty;
        return;
    }
    if (g_kicking) {
        if (!time_reached(g_kick_until)) {
            fan_apply_pwm_hw(100);
            g_fan_duty = duty;
            return;
        }
        g_kicking = false;
    }
    uint8_t clamped = fan_clamp_duty(duty, g_fan_min);
    fan_apply_pwm_hw(clamped);
    g_fan_duty = clamped;
}

}  // namespace

void board_init() {
    g_adc_lock = spin_lock_instance(spin_lock_claim_unused(true));
    adc_init();
    adc_set_temp_sensor_enabled(true);

    g_led_offset = pio_add_program(g_led_pio, &ws2812_program);
    ws2812_program_init(g_led_pio, g_led_sm, g_led_offset, config::kLedPin, 800000, false);
    g_led_dma = dma_claim_unused_channel(true);
    dma_channel_config cfg = dma_channel_get_default_config(g_led_dma);
    channel_config_set_transfer_data_size(&cfg, DMA_SIZE_32);
    channel_config_set_read_increment(&cfg, false);
    channel_config_set_write_increment(&cfg, false);
    channel_config_set_dreq(&cfg, pio_get_dreq(g_led_pio, g_led_sm, true));
    dma_channel_configure(g_led_dma, &cfg, &g_led_pio->txf[g_led_sm], &g_led_grb, 1, false);
    led_off();

    gpio_set_function(config::kFanPin, GPIO_FUNC_PWM);
    g_fan_slice = pwm_gpio_to_slice_num(config::kFanPin);
    g_fan_chan = pwm_gpio_to_channel(config::kFanPin);
    fan_apply_pwm_hw(0);
    g_board_ready = true;
}

void led_set_rgb(uint8_t r, uint8_t g, uint8_t b) {
    g_led_r = r;
    g_led_g = g;
    g_led_b = b;
    led_push();
}

void led_off() {
    led_set_rgb(0, 0, 0);
}

void led_get_rgb(uint8_t* r, uint8_t* g, uint8_t* b) {
    if (r) *r = g_led_r;
    if (g) *g = g_led_g;
    if (b) *b = g_led_b;
}

void fan_init() {
    fan_drive(0);
}

void fan_set_mode(FanMode mode) {
    g_fan_mode = mode;
    if (mode == FanMode::Off) {
        g_auto_state.running = false;
        fan_drive(0);
    } else if (mode == FanMode::Manual && g_fan_duty == 0) {
        fan_drive(100);
    }
}

void fan_set_duty(uint8_t percent) {
    g_fan_mode = percent == 0 ? FanMode::Off : FanMode::Manual;
    fan_drive(percent);
}

void fan_set_pwm_hz(uint32_t hz) {
    if (hz < config::kFanPwmHzMin) hz = config::kFanPwmHzMin;
    if (hz > config::kFanPwmHzMax) hz = config::kFanPwmHzMax;
    g_fan_hz = hz;
    fan_apply_pwm_hw(g_kicking ? 100 : g_fan_duty);
}

void fan_set_min_duty(uint8_t percent) {
    if (percent > 100) percent = 100;
    g_fan_min = percent;
    g_auto_cfg.min_duty = percent;
    if (g_fan_duty > 0 && !g_kicking) {
        fan_drive(g_fan_duty);
    }
}

void fan_set_kick_ms(uint32_t ms) {
    if (ms > 5000) ms = 5000;
    g_fan_kick_ms = ms;
}

void fan_set_auto_thresholds(float on_c, float off_c) {
    if (off_c >= on_c) {
        off_c = on_c - 1.0f;
    }
    g_auto_cfg.on_c = on_c;
    g_auto_cfg.off_c = off_c;
}

void fan_tick() {
    if (g_fan_mode == FanMode::Auto) {
        float temp = board_temp_c();
        fan_auto_update(&g_auto_state, temp, g_auto_cfg);
        fan_drive(fan_auto_duty(temp, g_auto_state, g_auto_cfg));
    } else if (g_kicking) {
        fan_drive(g_fan_duty);
    }
}

FanStatus fan_status() {
    FanStatus status;
    status.mode = g_fan_mode;
    status.duty = g_fan_duty;
    status.min_duty = g_fan_min;
    status.pwm_hz = g_fan_hz;
    status.kick_ms = g_fan_kick_ms;
    status.temp_c = board_temp_c();
    status.auto_on_c = g_auto_cfg.on_c;
    status.auto_off_c = g_auto_cfg.off_c;
    status.spinning = g_spinning;
    return status;
}

float board_temp_c() {
    uint32_t save = 0;
    if (g_adc_lock) {
        save = spin_lock_blocking(g_adc_lock);
    }
    adc_select_input(ADC_TEMPERATURE_CHANNEL_NUM);
    uint16_t raw = adc_read();
    if (g_adc_lock) {
        spin_unlock(g_adc_lock, save);
    }
    const float conversion = 3.3f / 4096.0f;
    float voltage = raw * conversion;
    return 27.0f - (voltage - 0.706f) / 0.001721f;
}

bool board_set_clock_khz(uint32_t khz) {
    if (khz != config::kPioUsbSysKhz && khz != config::kDefaultSysKhz) {
        return false;
    }
    if (!set_sys_clock_khz(khz, true)) {
        return false;
    }
    if (g_board_ready) {
        led_program_clock();
        fan_apply_pwm_hw(g_kicking ? 100 : g_fan_duty);
    }
    return true;
}

uint32_t board_clock_khz() {
    return clock_get_hz(clk_sys) / 1000u;
}

void heartbeat_set_enabled(bool enabled) {
    g_heartbeat_on = enabled;
}

bool heartbeat_enabled() {
    return g_heartbeat_on;
}

uint32_t heartbeat_count() {
    return g_heartbeat_count;
}

void heartbeat_tick() {
    if (g_heartbeat_on) {
        g_heartbeat_count = g_heartbeat_count + 1;
    }
}

}  // namespace gridos
