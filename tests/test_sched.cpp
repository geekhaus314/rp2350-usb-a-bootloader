#include "gridos/sched_policy.h"

#include <cstdio>

using namespace gridos;

static int g_fails = 0;

static void expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        g_fails += 1;
    }
}

int main() {
    CellView cells[4] = {};
    cells[0] = {0, 7, 0, -1, false, CellState::Ready};     // idle0
    cells[1] = {1, 7, 1, -1, false, CellState::Ready};     // idle1
    cells[2] = {2, 3, 0, -1, false, CellState::Ready};     // cli on core 0
    cells[3] = {3, 2, 1, -1, false, CellState::Ready};     // worker on core 1

    expect(sched_pick(cells, 4, 0, -1) == 2, "core0 picks higher priority cli");
    expect(sched_pick(cells, 4, 1, -1) == 3, "core1 picks worker");

    cells[2].state = CellState::Running;
    cells[2].running_on = 0;
    expect(sched_pick(cells, 4, 0, 2) == 2, "running cell stays if still best");

    cells[2].state = CellState::Sleeping;
    cells[2].running_on = -1;
    expect(sched_pick(cells, 4, 0, -1) == 0, "core0 falls back to idle0");

    cells[3].migratable = true;
    cells[3].affinity = 1;
    cells[3].state = CellState::Ready;
    expect(sched_pick(cells, 4, 0, -1) == 3, "migratable cell can be stolen by core0");

    cells[3].state = CellState::Running;
    cells[3].running_on = 1;
    expect(sched_pick(cells, 4, 0, -1) == 0, "cannot steal a cell already running on core1");

    if (g_fails) {
        std::fprintf(stderr, "%d scheduler tests failed\n", g_fails);
        return 1;
    }
    std::puts("sched ok");
    return 0;
}
