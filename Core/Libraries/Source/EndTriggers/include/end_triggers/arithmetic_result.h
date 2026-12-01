#pragma once

#include "arithmetic_error.h"

#include <cstdint>
#include <optional>

namespace etg {

    // The value of an integer operation, or why it has none.
    struct ArithmeticResult {
        std::int32_t value = 0;
        std::optional<ArithmeticError> arithmeticError;
    };
}
