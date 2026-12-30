#pragma once

#include <stdint.h>

extern "C" {
void grid_pendsv_handler(void);
void grid_start_first_cell(uint32_t* sp);
uint32_t* grid_switch_context(uint32_t* old_sp);
void grid_trigger_pendsv(void);
void grid_request_reschedule(void);
}
