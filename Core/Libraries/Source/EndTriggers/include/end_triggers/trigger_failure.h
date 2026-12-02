#pragma once

#include "runtime_error.h"

#include <cstdint>

namespace etg {

    // A run of a trigger that a runtime error aborted.
    struct TriggerFailure {
        std::uint32_t triggerIndex = 0;
        RuntimeError runtimeError;

        bool operator==(const TriggerFailure&) const = default;
    };
}
