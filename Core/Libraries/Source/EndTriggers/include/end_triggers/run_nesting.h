#pragma once

#include "function_id.h"

#include <cstdint>
#include <optional>

namespace etg {

    // How deep the runs of the virtual machine are nested (END-TRIGGERS-DESIGN.md 9.1). An engine
    // event runs its triggers at once, so an action that raises one (later: one that kills an object)
    // starts runs inside its own run. depth is the number of runs in progress. refusedEvent is the
    // first event raised while maximumNestedRuns runs were in progress: none of its triggers ran, and
    // the innermost run fails with RuntimeErrorKind::eventDepth when the engine call that raised the
    // event returns (which clears it).
    struct RunNesting {
        std::uint32_t depth = 0;
        std::optional<FunctionId> refusedEvent;
    };
}
