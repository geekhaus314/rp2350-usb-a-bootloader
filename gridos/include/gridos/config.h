#pragma once

#include <stdint.h>

// gridOS board and kernel configuration. Change the fan pin here only.
namespace gridos {
namespace config {

constexpr uint32_t kDefaultSysKhz = 150000;   // RP2350 datasheet clk_sys
constexpr uint32_t kPioUsbSysKhz = 120000;    // restore point for future PIO-USB
constexpr uint32_t kMinSysKhz = 48000;
constexpr uint32_t kMaxSysKhz = 150000;       // stay inside the 1.10 V / 150 MHz rating

constexpr unsigned kLedPin = 16;              // onboard WS2812, not on the header
constexpr unsigned kPioUsbDpPin = 12;
constexpr unsigned kPioUsbDmPin = 13;

// Waveshare RP2350-USB-A exposes GP0-GP10 and GP26-GP29 on header P1.
// GP10 is PWM-capable and is not GP12/GP13/GP16.
constexpr unsigned kFanPin = 10;

constexpr uint32_t kFanPwmHzDefault = 1000;   // 1 kHz suits older 2-wire fans and opto modules
constexpr uint32_t kFanPwmHzMin = 50;
constexpr uint32_t kFanPwmHzMax = 25000;
constexpr uint8_t kFanMinDutyDefault = 40;    // many salvaged 2-wire fans stall below this
constexpr uint32_t kFanKickMsDefault = 500;
constexpr float kFanAutoOnCDefault = 45.0f;
constexpr float kFanAutoOffCDefault = 38.0f;

constexpr int kMaxCells = 16;
constexpr int kMaxPrio = 8;                   // 0 is highest
constexpr uint32_t kTickHz = 1000;
constexpr uint32_t kTraceDepth = 64;

constexpr uint32_t kStackPaint = 0xA5A5A5A5u;

}  // namespace config
}  // namespace gridos
