#pragma once

#include <stdint.h>

namespace gridos {

enum class CellState : uint8_t {
    Unused = 0,
    Ready,
    Running,
    Sleeping,
    Blocked,
    Dead,
};

struct CellView {
    uint8_t id;
    uint8_t priority;     // 0 = highest
    int8_t affinity;      // 0, 1, or -1 for either core
    int8_t running_on;    // core id while Running, otherwise -1
    bool migratable;
    CellState state;
};

// Ready-grid pick: highest priority runnable cell for this core.
// Ties keep `current_id` if it is still eligible, otherwise lowest id.
// Returns -1 when only idle work remains.
int sched_pick(const CellView* cells, int count, int core, int current_id);

const char* cell_state_name(CellState state);

}  // namespace gridos
