#pragma once

#include "engine_event.h"
#include "map_initialization_event.h"
#include "periodic_event.h"

#include <variant>

namespace etg {

    // What a compiled trigger listens to: one per line of its events block.
    struct TriggerEvent {
        std::variant<MapInitializationEvent, PeriodicEvent, EngineEvent> event;

        bool operator==(const TriggerEvent&) const = default;
    };
}
