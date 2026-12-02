#pragma once

#include "function_id.h"

namespace etg {

    // An event the engine raises (unit.dies()): the triggers listening to it run at the moment it is
    // raised, with its event responses (VirtualMachine::raiseEvent).
    struct EngineEvent {
        FunctionId functionId = 0;

        bool operator==(const EngineEvent&) const = default;
    };
}
