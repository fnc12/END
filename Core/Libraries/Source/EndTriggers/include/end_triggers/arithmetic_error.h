#pragma once

#include <cstdint>
#include <string_view>

namespace etg {

    // Why an integer operation has no result.
    enum class ArithmeticError : std::uint8_t {
        overflow,
        divisionByZero,
    };

    // The message of an arithmetic error, shared by the checker and the runtime
    // (END-TRIGGERS-DESIGN.md 10.3): "integer overflow", "division by zero".
    constexpr std::string_view arithmeticErrorText(ArithmeticError arithmeticError) {
        if (arithmeticError == ArithmeticError::overflow) {
            return "integer overflow";
        }
        return "division by zero";
    }
}
