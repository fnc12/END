#pragma once

// Integer arithmetic of the trigger language (END-TRIGGERS-DESIGN.md, 9.2), Swift style: int32, two's
// complement; + - * and unary - trap on overflow, &+ &- &* wrap. Every operation is computed in
// int64 and range checked, so the check is exact and the same on every platform. / truncates
// toward zero, % has the sign of the dividend; a zero divisor and INT32_MIN / -1 (or % -1) are
// errors. The checker folds constants with it; the VM will run it. distance of two positions is an exact
// integer square root: no floats, the same on every platform. Fixed numbers (Q16.16 cells, fixed_point.h) follow
// the same trap rules: + - as integers, * and / give the exact product and quotient rounded to the nearest cell, ties
// to even (as C rounds a double result), with 64-bit integers only; a result outside the cell is overflow, a zero
// divisor an error. A wait's frames are its fixed seconds times 30 rounded up, exact in 64 bits. Degrees and radians of
// a fixed angle are exact products and quotients with pi as a fraction, rounded as * and /.

#include "arithmetic_result.h"
#include "binary_operator.h"
#include "fixed_point.h"
#include "logic_frames.h"
#include "position.h"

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

        // A fixed-number operator (add, subtract, multiply, divide) on two Q16.16 cells: + and - add and subtract
        // the cells; * and / take the exact product and quotient and round it to the nearest cell, a result exactly
        // halfway to the even one, as C rounds a double result (1 step * 0.5 is 0, 3 steps * 0.5 is 2, -1 step * 0.5
        // is 0; 2.0 / 3.0 is 0.6667 and a bit, -2.0 / 3.0 its negative). Integers only, in 64 bits. A result outside
        // the cell (after the rounding) is overflow, a zero divisor divisionByZero; the other operators (%, the
        // wrapping ones, comparisons, and/or) give 0.
        constexpr ArithmeticResult
        applyFixed(BinaryOperator binaryOperator, std::int32_t leftValue, std::int32_t rightValue) const {
            const auto wideLeft = static_cast<std::int64_t>(leftValue);
            const auto wideRight = static_cast<std::int64_t>(rightValue);
            switch (binaryOperator) {
                case BinaryOperator::add:
                    return checked(wideLeft + wideRight);
                case BinaryOperator::subtract:
                    return checked(wideLeft - wideRight);
                case BinaryOperator::multiply:
                    return checked(roundedProduct(wideLeft * wideRight));
                case BinaryOperator::divide:
                    if (rightValue == 0) {
                        return ArithmeticResult{0, ArithmeticError::divisionByZero};
                    }
                    return checked(roundedQuotient(wideLeft * fixedOne, wideRight));
                default:
                    return ArithmeticResult{0, std::nullopt};
            }
        }

        // fixed(n) of the function table: the integer as a fixed number, its cell n * 2^16. n is in
        // fixedIntegerRange (the parameter's range checks it first); a value outside it wraps, never undefined.
        constexpr std::int32_t fixedOfInteger(std::int32_t value) const {
            return static_cast<std::int32_t>(static_cast<std::uint32_t>(value) << fixedFractionBits);
        }

        // math.deg_to_rad of the function table: a fixed number of degrees as radians, degrees * pi / 180 with pi as
        // piNumerator / piDenominator, rounded to the nearest cell as * and / round (ties to even), in
        // 64 bits. It cannot overflow: the result is at most 572 radians.
        constexpr std::int32_t degreesToRadians(std::int32_t degrees) const {
            return static_cast<std::int32_t>(
                roundedQuotient(static_cast<std::int64_t>(degrees) * piNumerator, 180 * piDenominator));
        }

        // math.rad_to_deg of the function table: a fixed number of radians as degrees, radians * 180 / pi rounded as
        // degreesToRadians rounds. A result past the cell (beyond about 572 radians either way) is held at the
        // nearest end of the cell, never an error: an angle has no use there.
        constexpr std::int32_t radiansToDegrees(std::int32_t radians) const {
            const std::int64_t degrees =
                roundedQuotient(static_cast<std::int64_t>(radians) * 180 * piDenominator, piNumerator);
            if (degrees > std::numeric_limits<std::int32_t>::max()) {
                return std::numeric_limits<std::int32_t>::max();
            }
            if (degrees < std::numeric_limits<std::int32_t>::min()) {
                return std::numeric_limits<std::int32_t>::min();
            }
            return static_cast<std::int32_t>(degrees);
        }

        // wait(seconds): the logic frames a wait of that fixed number of seconds lasts, seconds * 30 rounded up,
        // computed from the Q16.16 cell in 64 bits (exact: 1.5 is 45 frames, 0.05 two); at least 1. None for 0 seconds
        // or less (the run fails with out_of_range).
        constexpr std::optional<std::uint32_t> waitFrames(std::int32_t seconds) const {
            if (seconds <= 0) {
                return std::nullopt;
            }
            const std::int64_t scaled = static_cast<std::int64_t>(seconds) * logicFramesPerSecond;
            return static_cast<std::uint32_t>((scaled + fixedOne - 1) / fixedOne);
        }

        // Unary -: traps on INT32_MIN (of an integer, and of a fixed number's cell: -(-32768.0)).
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

        // distance of the function table: the 2D distance between two position cells in whole world units, the
        // integer square root (rounded down) of dx * dx + dy * dy in 64 bits; -1 when either is no_position(). The
        // largest, between opposite corners of the positions, is 92679: it cannot overflow.
        constexpr std::int32_t distance(std::int32_t fromCell, std::int32_t toCell) const {
            if (fromCell == noPositionValue || toCell == noPositionValue) {
                return -1;
            }
            const Position from = Position::ofCell(fromCell);
            const Position to = Position::ofCell(toCell);
            const std::int64_t deltaX = static_cast<std::int64_t>(to.x) - from.x;
            const std::int64_t deltaY = static_cast<std::int64_t>(to.y) - from.y;
            return integerSquareRoot(static_cast<std::uint64_t>(deltaX * deltaX + deltaY * deltaY));
        }

      private:
        // pi as a fraction for the angle conversions: 103993 / 33102 is 3.14159265301, 2 * 10^-10 from pi, far below a
        // cell's step at every angle a cell holds; with it no product of the conversions leaves 64 bits.
        static constexpr std::int64_t piNumerator = 103993;
        static constexpr std::int64_t piDenominator = 33102;

        // A product of two cells (2^32 times the exact value) as the nearest cell, ties to even. The arithmetic shift
        // (defined since C++20) is the floor; the low 16 bits are the remainder above it, 0 .. 65535 also for a
        // negative product, so one rule rounds both signs.
        constexpr std::int64_t roundedProduct(std::int64_t product) const {
            const std::int64_t floorCell = product >> fixedFractionBits;
            const std::int64_t remainder = product & (fixedOne - 1);
            const std::int64_t half = fixedOne / 2;
            if (remainder > half || (remainder == half && (floorCell & 1) != 0)) {
                return floorCell + 1;
            }
            return floorCell;
        }

        // dividend / divisor (divisor not 0) rounded to the nearest integer, ties to even: the magnitudes are divided,
        // rounded and given the quotient's sign, so a negative result rounds like its positive mirror. The dividend
        // is at most 2^54 in magnitude (a cell times 2^16, or a cell times the factor of an angle conversion), the
        // divisor a cell or such a factor: no step overflows.
        constexpr std::int64_t roundedQuotient(std::int64_t dividend, std::int64_t divisor) const {
            const std::int64_t dividendMagnitude = dividend < 0 ? -dividend : dividend;
            const std::int64_t divisorMagnitude = divisor < 0 ? -divisor : divisor;
            std::int64_t quotientMagnitude = dividendMagnitude / divisorMagnitude;
            const std::int64_t twiceRemainder = (dividendMagnitude % divisorMagnitude) * 2;
            if (twiceRemainder > divisorMagnitude ||
                (twiceRemainder == divisorMagnitude && (quotientMagnitude & 1) != 0)) {
                ++quotientMagnitude;
            }
            const bool negative = (dividend < 0) != (divisor < 0);
            return negative ? -quotientMagnitude : quotientMagnitude;
        }

        // The largest root whose square is at most the value, digit by digit in base 4: integers only.
        constexpr std::int32_t integerSquareRoot(std::uint64_t value) const {
            std::uint64_t remainder = value;
            std::uint64_t root = 0;
            std::uint64_t bit = std::uint64_t{1} << 62;
            while (bit > remainder) {
                bit >>= 2;
            }
            while (bit != 0) {
                if (remainder >= root + bit) {
                    remainder -= root + bit;
                    root = (root >> 1) + bit;
                } else {
                    root >>= 1;
                }
                bit >>= 2;
            }
            return static_cast<std::int32_t>(root);
        }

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
