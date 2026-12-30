#include "gridos/sched_policy.h"

namespace gridos {

static bool eligible(const CellView& cell, int core, int current_id) {
    if (cell.state == CellState::Running) {
        return cell.id == current_id && cell.running_on == core;
    }
    if (cell.state != CellState::Ready) {
        return false;
    }
    if (cell.affinity < 0 || cell.affinity == core) {
        return true;
    }
    return cell.migratable;
}

int sched_pick(const CellView* cells, int count, int core, int current_id) {
    int best = -1;
    uint8_t best_prio = 0xFF;

    for (int i = 0; i < count; ++i) {
        const CellView& cell = cells[i];
        if (!eligible(cell, core, current_id)) {
            continue;
        }
        if (best < 0 || cell.priority < best_prio ||
            (cell.priority == best_prio && cell.id == current_id) ||
            (cell.priority == best_prio && best != current_id && cell.id < cells[best].id)) {
            best = i;
            best_prio = cell.priority;
        }
    }
    return best;
}

const char* cell_state_name(CellState state) {
    switch (state) {
        case CellState::Unused: return "unused";
        case CellState::Ready: return "ready";
        case CellState::Running: return "run";
        case CellState::Sleeping: return "sleep";
        case CellState::Blocked: return "block";
        case CellState::Dead: return "dead";
    }
    return "?";
}

}  // namespace gridos
