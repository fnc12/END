#pragma once

#include "process.h"
#include "runtime_error.h"

#include <optional>

namespace etg {

    // A new process with the start values applied, and the error that stopped them, if any.
    struct StartResult {
        Process process;
        std::optional<RuntimeError> runtimeError;
    };
}
