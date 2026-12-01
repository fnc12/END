#pragma once

#include <cstdint>
#include <string_view>

namespace etg {

    // The operators with one operand: - (traps on INT32_MIN) and not.
    enum class UnaryOperator : std::uint8_t {
        negate,
        logicalNot,
    };

    // The operator as written: "-" or "not".
    constexpr std::string_view operatorText(UnaryOperator unaryOperator) {
        if (unaryOperator == UnaryOperator::negate) {
            return "-";
        }
        return "not";
    }
}
