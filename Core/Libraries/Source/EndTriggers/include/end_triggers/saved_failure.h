#pragma once

#include "runtime_error_kind.h"

#include <cstdint>
#include <string>

namespace etg {

    // A trigger's failed mark as a save game keeps it (END-TRIGGERS-DESIGN.md 9.8): the runtime error,
    // with where it happened both as the instruction (exact while the program is the same) and as the
    // line path of the instruction's source (actions/2/then/0), which stays the same when the same
    // trigger set is compiled by another build. The line path is empty in a save of an older layout.
    struct SavedFailure {
        RuntimeErrorKind runtimeErrorKind = RuntimeErrorKind::overflow;
        std::uint32_t frame = 0;
        std::uint32_t instructionIndex = 0;
        std::string linePath;
        std::int32_t firstOperand = 0;
        std::int32_t secondOperand = 0;

        bool operator==(const SavedFailure&) const = default;
    };
}
