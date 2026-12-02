#pragma once

#include "runtime_error_kind.h"

#include <cstdint>

namespace etg {

    // A runtime error: when (the logic frame), where (the instruction; its source names the trigger,
    // the line and the expression) and with what (the operands: the left and right value of an
    // operator, the value written and its key, the argument and its parameter's number, the budget).
    struct RuntimeError {
        RuntimeErrorKind runtimeErrorKind = RuntimeErrorKind::overflow;
        std::uint32_t frame = 0;
        std::uint32_t instructionIndex = 0;
        std::int32_t firstOperand = 0;
        std::int32_t secondOperand = 0;

        bool operator==(const RuntimeError&) const = default;
    };
}
