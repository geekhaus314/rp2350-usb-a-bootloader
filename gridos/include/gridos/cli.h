#pragma once

namespace gridos {

void cli_init();
void cli_run(void* arg);
void usb_pump_run(void* arg);
void heartbeat_run(void* arg);
void fan_run(void* arg);

}  // namespace gridos
