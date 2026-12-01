#pragma once

#include "constness.h"

#include "end_triggers/value_type.h"

#include <cstdint>
#include <optional>

namespace etg {

    // What the checker found out about an expression.
    struct ExpressionFacts {
        std::optional<ValueType> valueType{};  // none: an error was reported below, report nothing more
        Constness constness = Constness::none;
        std::int32_t value = 0;  // folded: the integer, or 0/1
    };
}
