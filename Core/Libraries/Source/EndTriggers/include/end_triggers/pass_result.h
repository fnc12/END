#pragma once

#include "trigger_failure.h"

#include <vector>

namespace etg {

    // What a pass or a raised engine event reports: every aborted run, in the order they ran (the
    // failed marks are in the process). The runs of events raised inside these runs are reported by
    // their own raiseEvent.
    struct PassResult {
        std::vector<TriggerFailure> triggerFailures;
    };
}
