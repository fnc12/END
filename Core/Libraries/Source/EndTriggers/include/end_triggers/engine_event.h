#pragma once

#include "function_id.h"

namespace etg {

    // An event the engine raises (unit.dies()): it is queued in the process with its event
    // responses and handled in the next pass.
    struct EngineEvent {
        FunctionId functionId = 0;

        bool operator==(const EngineEvent&) const = default;
    };
}
