#pragma once

// Integer arithmetic of the trigger language (END-TRIGGERS-DESIGN.md, 9.2), Swift style: int32, two's
// complement; + - * and unary - trap on overflow, &+ &- &* wrap. Every operation is computed in
// int64 and range checked, so the check is exact and the same on every platform. / truncates
// toward zero, % has the sign of the dividend; a zero divisor and INT32_MIN / -1 (or % -1) are
// errors. The checker folds constants with these functions; the VM will run them.

#include "model.h"

#include <cstdint>
#include <limits>
#include <optional>

namespace etg {

    enum class ArithmeticError : std::uint8_t { overflow, divisionByZero };

    struct ArithmeticResult {
        std::int32_t value = 0;
        std::optional<ArithmeticError> error;
    };

    namespace detail {
        constexpr ArithmeticResult checked(std::int64_t wide) {
            if (wide < std::numeric_limits<std::int32_t>::min() || wide > std::numeric_limits<std::int32_t>::max()) {
                return {0, ArithmeticError::overflow};
            }
            return {static_cast<std::int32_t>(wide), std::nullopt};
        }
        constexpr std::int32_t wrapped(std::uint32_t bits) {
            return static_cast<std::int32_t>(bits);  // modular since C++20
        }
    }

    // An integer operator (add ... mod) on two values; comparisons and and/or are not arithmetic.
    constexpr ArithmeticResult arithmetic(BinaryOp op, std::int32_t a, std::int32_t b) {
        const auto wa = static_cast<std::int64_t>(a);
        const auto wb = static_cast<std::int64_t>(b);
        switch (op) {
            case BinaryOp::add:
                return detail::checked(wa + wb);
            case BinaryOp::sub:
                return detail::checked(wa - wb);
            case BinaryOp::mul:
                return detail::checked(wa * wb);
            case BinaryOp::wrappingAdd:
                return {detail::wrapped(static_cast<std::uint32_t>(a) + static_cast<std::uint32_t>(b)), std::nullopt};
            case BinaryOp::wrappingSub:
                return {detail::wrapped(static_cast<std::uint32_t>(a) - static_cast<std::uint32_t>(b)), std::nullopt};
            case BinaryOp::wrappingMul:
                return {detail::wrapped(static_cast<std::uint32_t>(a) * static_cast<std::uint32_t>(b)), std::nullopt};
            case BinaryOp::div:
                if (b == 0) {
                    return {0, ArithmeticError::divisionByZero};
                }
                return detail::checked(wa / wb);
            case BinaryOp::mod:
                if (b == 0) {
                    return {0, ArithmeticError::divisionByZero};
                }
                if (b == -1) {  // INT32_MIN % -1 overflows like INT32_MIN / -1 (Swift)
                    return a == std::numeric_limits<std::int32_t>::min()
                               ? ArithmeticResult{0, ArithmeticError::overflow}
                               : ArithmeticResult{0, std::nullopt};
                }
                return {static_cast<std::int32_t>(wa % wb), std::nullopt};
            default:
                return {0, std::nullopt};
        }
    }

    constexpr ArithmeticResult negate(std::int32_t a) {
        return detail::checked(-static_cast<std::int64_t>(a));
    }

    // Whether the operator is one of the integer operators above.
    constexpr bool isArithmetic(BinaryOp op) {
        return op <= BinaryOp::mod;
    }
    constexpr bool isComparison(BinaryOp op) {
        return op >= BinaryOp::eq && op <= BinaryOp::ge;
    }
    constexpr bool isLogical(BinaryOp op) {
        return op == BinaryOp::and_ || op == BinaryOp::or_;
    }

    // The message of an arithmetic error, shared by the checker and the runtime (10.3):
    // "integer overflow", "division by zero".
    constexpr const char* errorText(ArithmeticError error) {
        return error == ArithmeticError::overflow ? "integer overflow" : "division by zero";
    }
}
