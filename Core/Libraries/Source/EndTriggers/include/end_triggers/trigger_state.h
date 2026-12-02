#pragma once

#include "runtime_error.h"

#include <optional>

namespace etg {

    // The live state of one trigger: on or off, and its failed mark (its first runtime error). The
    // mark is only for reporting: a failed trigger stays on and runs again at its next event.
    struct TriggerState {
        bool on = true;
        std::optional<RuntimeError> failure;

        bool operator==(const TriggerState&) const = default;
    };
}
