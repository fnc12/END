#pragma once

// Integer arithmetic of the trigger language (END-TRIGGERS-DESIGN.md, 9.2), Swift style: int32, two's
// complement; + - * and unary - trap on overflow, &+ &- &* wrap. Every operation is computed in
// int64 and range checked, so the check is exact and the same on every platform. / truncates
// toward zero, % has the sign of the dividend; a zero divisor and INT32_MIN / -1 (or % -1) are
// errors. The checker folds constants with it; the VM will run it.

#include "arithmetic_result.h"
#include "binary_operator.h"

#include <cstdint>
#include <limits>
#include <optional>

namespace etg {

    class Arithmetic {
      public:
        // An integer operator (add ... remainder) on two values; comparisons and and/or are not
        // arithmetic and give 0.
        constexpr ArithmeticResult
        apply(BinaryOperator binaryOperator, std::int32_t leftValue, std::int32_t rightValue) const {
            const auto wideLeft = static_cast<std::int64_t>(leftValue);
            const auto wideRight = static_cast<std::int64_t>(rightValue);
            const auto bitsLeft = static_cast<std::uint32_t>(leftValue);
            const auto bitsRight = static_cast<std::uint32_t>(rightValue);
            switch (binaryOperator) {
                case BinaryOperator::add:
                    return checked(wideLeft + wideRight);
                case BinaryOperator::subtract:
                    return checked(wideLeft - wideRight);
                case BinaryOperator::multiply:
                    return checked(wideLeft * wideRight);
                case BinaryOperator::wrappingAdd:
                    return wrapped(bitsLeft + bitsRight);
                case BinaryOperator::wrappingSubtract:
                    return wrapped(bitsLeft - bitsRight);
                case BinaryOperator::wrappingMultiply:
                    return wrapped(bitsLeft * bitsRight);
                case BinaryOperator::divide:
                    if (rightValue == 0) {
                        return ArithmeticResult{0, ArithmeticError::divisionByZero};
                    }
                    return checked(wideLeft / wideRight);
                case BinaryOperator::remainder:
                    if (rightValue == 0) {
                        return ArithmeticResult{0, ArithmeticError::divisionByZero};
                    }
                    // INT32_MIN % -1 overflows like INT32_MIN / -1 (Swift).
                    if (rightValue == -1 && leftValue == std::numeric_limits<std::int32_t>::min()) {
                        return ArithmeticResult{0, ArithmeticError::overflow};
                    }
                    return ArithmeticResult{static_cast<std::int32_t>(wideLeft % wideRight), std::nullopt};
                default:
                    return ArithmeticResult{0, std::nullopt};
            }
        }

        // Unary -: traps on INT32_MIN.
        constexpr ArithmeticResult negate(std::int32_t value) const {
            return checked(-static_cast<std::int64_t>(value));
        }

        // min, max and clamp of the function table: they cannot overflow. clamp is
        // min(max(value, low), high), so a low above high gives high.
        constexpr std::int32_t minimum(std::int32_t leftValue, std::int32_t rightValue) const {
            return leftValue < rightValue ? leftValue : rightValue;
        }

        constexpr std::int32_t maximum(std::int32_t leftValue, std::int32_t rightValue) const {
            return leftValue > rightValue ? leftValue : rightValue;
        }

        constexpr std::int32_t clamp(std::int32_t value, std::int32_t lowValue, std::int32_t highValue) const {
            return minimum(maximum(value, lowValue), highValue);
        }

      private:
        constexpr ArithmeticResult checked(std::int64_t wideValue) const {
            if (wideValue < std::numeric_limits<std::int32_t>::min() ||
                wideValue > std::numeric_limits<std::int32_t>::max()) {
                return ArithmeticResult{0, ArithmeticError::overflow};
            }
            return ArithmeticResult{static_cast<std::int32_t>(wideValue), std::nullopt};
        }

        constexpr ArithmeticResult wrapped(std::uint32_t bits) const {
            return ArithmeticResult{static_cast<std::int32_t>(bits), std::nullopt};  // modular since C++20
        }
    };
}
