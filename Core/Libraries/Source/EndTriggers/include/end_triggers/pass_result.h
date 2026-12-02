#pragma once

#include "trigger_failure.h"

#include <vector>

namespace etg {

    // What a pass reports: every aborted run, in the order they ran (the failed marks are in the
    // process).
    struct PassResult {
        std::vector<TriggerFailure> triggerFailures;
    };
}
