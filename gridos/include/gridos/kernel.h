#pragma once

#include <stddef.h>
#include <stdint.h>

#include "gridos/sched_policy.h"

namespace gridos {

using CellFn = void (*)(void* arg);

struct CellInfo {
    uint8_t id;
    char name[16];
    CellState state;
    uint8_t priority;
    int8_t affinity;
    int8_t running_on;
    uint32_t stack_size;
    uint32_t stack_used;
    uint32_t switches;
};

struct Mutex {
    volatile uint8_t locked;
    int8_t owner;
    uint16_t wait_mask;
};

struct Semaphore {
    volatile int16_t count;
    uint16_t wait_mask;
};

void kernel_init();
int cell_create(const char* name, CellFn fn, void* arg, uint32_t* stack, size_t words,
                uint8_t priority, int8_t affinity, bool migratable);
void kernel_start();  // never returns

void yield();
void sleep_ms(uint32_t ms);
void sleep_us(uint32_t us);

uint32_t ticks();
uint64_t uptime_us();
uint32_t cycles();
int current_cell_id();
int current_core();

int cell_count();
bool cell_info(int id, CellInfo* out);

void mutex_init(Mutex* mutex);
void mutex_lock(Mutex* mutex);
void mutex_unlock(Mutex* mutex);

void sem_init(Semaphore* sem, int16_t initial);
void sem_acquire(Semaphore* sem);
void sem_release(Semaphore* sem);

enum class TraceKind : uint8_t { Switch = 1, Wake, Sleep, Block, Kick };

struct TraceEvent {
    uint32_t tick;
    uint8_t core;
    uint8_t from_id;
    uint8_t to_id;
    TraceKind kind;
};

int trace_copy(TraceEvent* out, int max_events);
void trace_clear();

void console_write(const char* text);
void console_printf(const char* fmt, ...);
int console_getchar_timeout_us(uint32_t timeout_us);

}  // namespace gridos
