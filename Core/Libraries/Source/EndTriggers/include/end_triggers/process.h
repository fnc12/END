#pragma once

// The state of the running triggers (END-TRIGGERS-DESIGN.md 5.1): the values of the variables, each
// trigger's on/off state and failed mark, the queued engine events and whether the map
// initialization ran. It is logic state: saved in save games and in the logic CRC (9.8), the same on
// every client. Predefined variables are not here: their values live in the engine.

#include "queued_event.h"
#include "trigger_state.h"

#include <cstdint>
#include <vector>

namespace etg {

    struct Process {
        std::vector<std::int32_t> variableValues;
        std::vector<TriggerState> triggerStates;
        std::vector<QueuedEvent> queuedEvents;
        bool mapInitialized = false;

        bool operator==(const Process&) const = default;
    };
}
