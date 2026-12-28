#pragma once

// The state of the running triggers (END-TRIGGERS-DESIGN.md 5.1): the values of the variables, each
// trigger's on/off state and failed mark, and whether the map initialization ran. It is logic state:
// saved in save games and in the logic CRC (9.8), the same on every client. Predefined variables are
// not here: their values live in the engine. Engine events are not here either: they run their
// triggers when they are raised (9.1), so none is ever waiting between two frames.

#include "suspended_run.h"
#include "trigger_state.h"

#include <cstdint>
#include <vector>

namespace etg {

    struct Process {
        std::vector<std::int32_t> variableValues;
        std::vector<TriggerState> triggerStates;
        bool mapInitialized = false;
        // The runs that wait, in the order they were suspended (the order they resume in when due in one frame).
        std::vector<SuspendedRun> suspendedRuns;

        bool operator==(const Process&) const = default;
    };
}
