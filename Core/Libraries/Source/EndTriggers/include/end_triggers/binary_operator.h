#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace etg {

    // The operators with two operands, by precedence group: the integer operators (+ - * trap on
    // overflow, &+ &- &* wrap, / and % fail on a zero divisor and on INT32_MIN / -1), the
    // comparisons, and and/or.
    enum class BinaryOperator : std::uint8_t {
        add,
        subtract,
        multiply,
        wrappingAdd,
        wrappingSubtract,
        wrappingMultiply,
        divide,
        remainder,
        equal,
        notEqual,
        less,
        lessOrEqual,
        greater,
        greaterOrEqual,
        logicalAnd,
        logicalOr,
    };

    // The operators as written, in the order of BinaryOperator.
    inline constexpr std::array<std::string_view, 16> binaryOperatorTexts{
        "+",
        "-",
        "*",
        "&+",
        "&-",
        "&*",
        "/",
        "%",
        "==",
        "!=",
        "<",
        "<=",
        ">",
        ">=",
        "and",
        "or",
    };

    // The operator as written: "+", "&+", "==", "and", ...
    constexpr std::string_view operatorText(BinaryOperator binaryOperator) {
        return binaryOperatorTexts.at(static_cast<std::size_t>(binaryOperator));
    }

    // Whether the operator is an integer operator (add ... remainder).
    constexpr bool isArithmetic(BinaryOperator binaryOperator) {
        return binaryOperator <= BinaryOperator::remainder;
    }

    // Whether the operator is one of == != < <= > >=.
    constexpr bool isComparison(BinaryOperator binaryOperator) {
        return binaryOperator >= BinaryOperator::equal && binaryOperator <= BinaryOperator::greaterOrEqual;
    }

    // Whether the operator is and or or.
    constexpr bool isLogical(BinaryOperator binaryOperator) {
        return binaryOperator == BinaryOperator::logicalAnd || binaryOperator == BinaryOperator::logicalOr;
    }
}
