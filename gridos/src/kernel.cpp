#include "gridos/kernel.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "gridos/arch.h"
#include "gridos/config.h"
#include "hardware/exception.h"
#include "hardware/irq.h"
#include "hardware/sync.h"
#include "hardware/timer.h"
#include "pico/multicore.h"
#include "pico/platform.h"
#include "pico/stdlib.h"
#include "pico/time.h"

namespace gridos {
namespace {

constexpr uint32_t kExcReturnPsp = 0xFFFFFFFDu;
constexpr int kIdlePrio = config::kMaxPrio - 1;

struct Cell {
    CellView view;
    char name[16];
    uint32_t* stack;
    uint32_t stack_words;
    uint32_t* sp;
    CellFn fn;
    void* arg;
    uint64_t wake_us;
    uint32_t switches;
};

Cell g_cells[config::kMaxCells];
int g_cell_count = 0;
Cell* g_current[2] = {nullptr, nullptr};
spin_lock_t* g_lock = nullptr;
volatile uint32_t g_ticks = 0;
volatile bool g_started = false;
repeating_timer_t g_tick_timer;

TraceEvent g_trace[config::kTraceDepth];
volatile uint32_t g_trace_head = 0;

alignas(8) uint32_t g_idle_stack[2][256];

void lock_kernel(uint32_t* save) {
    *save = spin_lock_blocking(g_lock);
}

void unlock_kernel(uint32_t save) {
    spin_unlock(g_lock, save);
}

void fifo_reschedule_irq() {
    multicore_fifo_drain();
    multicore_fifo_clear_irq();
    grid_trigger_pendsv();
    __sev();
}

void install_fifo_irq() {
    uint irq = SIO_FIFO_IRQ_NUM(get_core_num());
    irq_set_exclusive_handler(irq, fifo_reschedule_irq);
    irq_set_enabled(irq, true);
}

void trace_push(TraceKind kind, uint8_t from_id, uint8_t to_id) {
    uint32_t slot = g_trace_head++ % config::kTraceDepth;
    g_trace[slot] = TraceEvent{g_ticks, static_cast<uint8_t>(get_core_num()), from_id, to_id, kind};
}

void refresh_sleepers_locked() {
    uint64_t now = time_us_64();
    for (int i = 0; i < g_cell_count; ++i) {
        Cell& cell = g_cells[i];
        if (cell.view.state == CellState::Sleeping && now >= cell.wake_us) {
            cell.view.state = CellState::Ready;
            trace_push(TraceKind::Wake, cell.view.id, cell.view.id);
        }
    }
}

Cell* pick_locked(int core) {
    refresh_sleepers_locked();
    CellView views[config::kMaxCells];
    for (int i = 0; i < g_cell_count; ++i) {
        views[i] = g_cells[i].view;
    }
    int current_id = g_current[core] ? g_current[core]->view.id : -1;
    int idx = sched_pick(views, g_cell_count, core, current_id);
    if (idx < 0) {
        return nullptr;
    }
    return &g_cells[idx];
}

void cell_exit_trampoline() {
    uint32_t save;
    lock_kernel(&save);
    Cell* self = g_current[get_core_num()];
    if (self) {
        self->view.state = CellState::Dead;
        self->view.running_on = -1;
    }
    unlock_kernel(save);
    while (true) {
        yield();
    }
}

void idle_main(void*) {
    while (true) {
        __wfe();
        yield();
    }
}

bool tick_callback(repeating_timer_t*) {
    g_ticks = g_ticks + 1;
    uint32_t save;
    lock_kernel(&save);
    refresh_sleepers_locked();
    unlock_kernel(save);
    grid_request_reschedule();
    return true;
}

void core1_main() {
    exception_set_exclusive_handler(PENDSV_EXCEPTION, grid_pendsv_handler);
    exception_set_priority(PENDSV_EXCEPTION, PICO_LOWEST_EXCEPTION_PRIORITY);
    install_fifo_irq();

    uint32_t save;
    lock_kernel(&save);
    Cell* first = pick_locked(1);
    if (first == nullptr) {
        first = &g_cells[1];  // core 1 idle
    }
    first->view.state = CellState::Running;
    first->view.running_on = 1;
    g_current[1] = first;
    uint32_t* sp = first->sp;
    unlock_kernel(save);

    grid_start_first_cell(sp);
    while (true) {
        tight_loop_contents();
    }
}

}  // namespace

extern "C" void grid_trigger_pendsv(void) {
    // PendSV set-pending bit in ICSR
    *((volatile uint32_t*)0xE000ED04) = 1u << 28;
}

extern "C" void grid_request_reschedule(void) {
    grid_trigger_pendsv();
    __sev();
    if (multicore_fifo_wready()) {
        multicore_fifo_push_blocking(0x47524944u);  // 'GRID'
    }
}

extern "C" uint32_t* __not_in_flash_func(grid_switch_context)(uint32_t* old_sp) {
    int core = get_core_num();
    uint32_t save;
    lock_kernel(&save);

    Cell* prev = g_current[core];
    if (prev) {
        prev->sp = old_sp;
        if (prev->view.state == CellState::Running) {
            prev->view.state = CellState::Ready;
            prev->view.running_on = -1;
        }
    }

    Cell* next = pick_locked(core);
    if (next == nullptr) {
        next = prev;
    }
    next->view.state = CellState::Running;
    next->view.running_on = static_cast<int8_t>(core);
    next->switches += 1;
    g_current[core] = next;
    if (prev) {
        trace_push(TraceKind::Switch, prev->view.id, next->view.id);
    }
    uint32_t* new_sp = next->sp;
    unlock_kernel(save);
    return new_sp;
}

static uint32_t* paint_and_init_stack(uint32_t* stack, size_t words, CellFn fn, void* arg) {
    for (size_t i = 0; i < words; ++i) {
        stack[i] = config::kStackPaint;
    }
    uint32_t* sp = stack + words;
    // Hardware frame
    *(--sp) = 0x01000000u;                                   // xPSR
    *(--sp) = reinterpret_cast<uint32_t>(fn) | 1u;           // PC
    *(--sp) = reinterpret_cast<uint32_t>(cell_exit_trampoline) | 1u;
    *(--sp) = 0;                                             // r12
    *(--sp) = 0;                                             // r3
    *(--sp) = 0;                                             // r2
    *(--sp) = 0;                                             // r1
    *(--sp) = reinterpret_cast<uint32_t>(arg);               // r0
    // Software frame, low to high: r4-r11, pad, EXC_RETURN, then the hardware frame.
    *(--sp) = kExcReturnPsp;
    *(--sp) = 0;  // pad so the software frame stays 8-byte aligned
    for (int i = 0; i < 8; ++i) {
        *(--sp) = 0;  // r11 .. r4
    }
    return sp;
}

void kernel_init() {
    memset(g_cells, 0, sizeof(g_cells));
    g_cell_count = 0;
    g_lock = spin_lock_instance(spin_lock_claim_unused(true));
    g_trace_head = 0;

    // Enable the DWT cycle counter used by `bench`.
    *reinterpret_cast<volatile uint32_t*>(0xE000EDFCu) |= (1u << 24);
    *reinterpret_cast<volatile uint32_t*>(0xE0001000u) |= 1u;

    cell_create("idle0", idle_main, nullptr, g_idle_stack[0], 256, kIdlePrio, 0, false);
    cell_create("idle1", idle_main, nullptr, g_idle_stack[1], 256, kIdlePrio, 1, false);
}

int cell_create(const char* name, CellFn fn, void* arg, uint32_t* stack, size_t words,
                uint8_t priority, int8_t affinity, bool migratable) {
    uint32_t save = 0;
    if (g_started) {
        lock_kernel(&save);
    }
    if (g_cell_count >= config::kMaxCells || stack == nullptr || words < 64) {
        if (g_started) {
            unlock_kernel(save);
        }
        return -1;
    }
    if (priority >= config::kMaxPrio) {
        priority = config::kMaxPrio - 1;
    }
    int id = g_cell_count++;
    Cell& cell = g_cells[id];
    cell.view.id = static_cast<uint8_t>(id);
    cell.view.priority = priority;
    cell.view.affinity = affinity;
    cell.view.running_on = -1;
    cell.view.migratable = migratable;
    cell.view.state = CellState::Ready;
    strncpy(cell.name, name ? name : "cell", sizeof(cell.name) - 1);
    cell.stack = stack;
    cell.stack_words = static_cast<uint32_t>(words);
    cell.fn = fn;
    cell.arg = arg;
    cell.sp = paint_and_init_stack(stack, words, fn, arg);
    cell.wake_us = 0;
    cell.switches = 0;
    if (g_started) {
        unlock_kernel(save);
        grid_request_reschedule();
    }
    return id;
}

void kernel_start() {
    exception_set_exclusive_handler(PENDSV_EXCEPTION, grid_pendsv_handler);
    exception_set_priority(PENDSV_EXCEPTION, PICO_LOWEST_EXCEPTION_PRIORITY);

    add_repeating_timer_ms(-1, tick_callback, nullptr, &g_tick_timer);
    g_started = true;

    multicore_launch_core1(core1_main);
    install_fifo_irq();

    uint32_t save;
    lock_kernel(&save);
    Cell* first = pick_locked(0);
    if (first == nullptr) {
        first = &g_cells[0];
    }
    first->view.state = CellState::Running;
    first->view.running_on = 0;
    g_current[0] = first;
    uint32_t* sp = first->sp;
    unlock_kernel(save);

    grid_start_first_cell(sp);
    while (true) {
        tight_loop_contents();
    }
}

void yield() {
    grid_trigger_pendsv();
    __asm volatile("isb");
}

void sleep_us(uint32_t us) {
    if (!g_started || us == 0) {
        busy_wait_us(us);
        return;
    }
    uint32_t save;
    lock_kernel(&save);
    Cell* self = g_current[get_core_num()];
    if (self) {
        self->wake_us = time_us_64() + us;
        self->view.state = CellState::Sleeping;
        self->view.running_on = -1;
        trace_push(TraceKind::Sleep, self->view.id, self->view.id);
    }
    unlock_kernel(save);
    yield();
}

void sleep_ms(uint32_t ms) {
    sleep_us(ms * 1000u);
}

uint32_t ticks() {
    return g_ticks;
}

uint64_t uptime_us() {
    return time_us_64();
}

uint32_t cycles() {
    return *reinterpret_cast<volatile uint32_t*>(0xE0001004u);  // DWT CYCCNT
}

int current_cell_id() {
    Cell* cell = g_current[get_core_num()];
    return cell ? cell->view.id : -1;
}

int current_core() {
    return get_core_num();
}

int cell_count() {
    return g_cell_count;
}

static uint32_t measure_stack(const Cell& cell) {
    uint32_t unused = 0;
    for (uint32_t i = 0; i < cell.stack_words; ++i) {
        if (cell.stack[i] != config::kStackPaint) {
            break;
        }
        unused += 1;
    }
    return (cell.stack_words - unused) * sizeof(uint32_t);
}

bool cell_info(int id, CellInfo* out) {
    if (id < 0 || id >= g_cell_count || out == nullptr) {
        return false;
    }
    uint32_t save;
    lock_kernel(&save);
    const Cell& cell = g_cells[id];
    out->id = cell.view.id;
    memcpy(out->name, cell.name, sizeof(out->name));
    out->state = cell.view.state;
    out->priority = cell.view.priority;
    out->affinity = cell.view.affinity;
    out->running_on = cell.view.running_on;
    out->stack_size = cell.stack_words * sizeof(uint32_t);
    out->stack_used = measure_stack(cell);
    out->switches = cell.switches;
    unlock_kernel(save);
    return true;
}

void mutex_init(Mutex* mutex) {
    mutex->locked = 0;
    mutex->owner = -1;
    mutex->wait_mask = 0;
}

void mutex_lock(Mutex* mutex) {
    while (true) {
        uint32_t save;
        lock_kernel(&save);
        if (!mutex->locked) {
            mutex->locked = 1;
            mutex->owner = static_cast<int8_t>(current_cell_id());
            unlock_kernel(save);
            return;
        }
        int id = current_cell_id();
        if (id >= 0) {
            mutex->wait_mask |= static_cast<uint16_t>(1u << id);
            g_cells[id].view.state = CellState::Blocked;
            g_cells[id].view.running_on = -1;
            trace_push(TraceKind::Block, static_cast<uint8_t>(id), static_cast<uint8_t>(id));
        }
        unlock_kernel(save);
        yield();
    }
}

void mutex_unlock(Mutex* mutex) {
    uint32_t save;
    lock_kernel(&save);
    mutex->locked = 0;
    mutex->owner = -1;
    for (int i = 0; i < g_cell_count; ++i) {
        if (mutex->wait_mask & (1u << i)) {
            mutex->wait_mask = static_cast<uint16_t>(mutex->wait_mask & ~(1u << i));
            if (g_cells[i].view.state == CellState::Blocked) {
                g_cells[i].view.state = CellState::Ready;
            }
            break;
        }
    }
    unlock_kernel(save);
    grid_request_reschedule();
}

void sem_init(Semaphore* sem, int16_t initial) {
    sem->count = initial;
    sem->wait_mask = 0;
}

void sem_acquire(Semaphore* sem) {
    while (true) {
        uint32_t save;
        lock_kernel(&save);
        if (sem->count > 0) {
            sem->count -= 1;
            unlock_kernel(save);
            return;
        }
        int id = current_cell_id();
        if (id >= 0) {
            sem->wait_mask |= static_cast<uint16_t>(1u << id);
            g_cells[id].view.state = CellState::Blocked;
            g_cells[id].view.running_on = -1;
        }
        unlock_kernel(save);
        yield();
    }
}

void sem_release(Semaphore* sem) {
    uint32_t save;
    lock_kernel(&save);
    if (sem->wait_mask) {
        for (int i = 0; i < g_cell_count; ++i) {
            if (sem->wait_mask & (1u << i)) {
                sem->wait_mask = static_cast<uint16_t>(sem->wait_mask & ~(1u << i));
                if (g_cells[i].view.state == CellState::Blocked) {
                    g_cells[i].view.state = CellState::Ready;
                }
                break;
            }
        }
    } else {
        sem->count += 1;
    }
    unlock_kernel(save);
    grid_request_reschedule();
}

int trace_copy(TraceEvent* out, int max_events) {
    if (out == nullptr || max_events <= 0) {
        return 0;
    }
    uint32_t head = g_trace_head;
    int available = head < config::kTraceDepth ? static_cast<int>(head) : static_cast<int>(config::kTraceDepth);
    if (available > max_events) {
        available = max_events;
    }
    uint32_t start = head - static_cast<uint32_t>(available);
    for (int i = 0; i < available; ++i) {
        out[i] = g_trace[(start + static_cast<uint32_t>(i)) % config::kTraceDepth];
    }
    return available;
}

void trace_clear() {
    g_trace_head = 0;
}

void console_write(const char* text) {
    if (text) {
        fputs(text, stdout);
    }
}

void console_printf(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
}

int console_getchar_timeout_us(uint32_t timeout_us) {
    return getchar_timeout_us(timeout_us);
}

}  // namespace gridos
