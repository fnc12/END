#pragma once

#include "end_triggers/expression.h"

#include <cstdint>
#include <variant>

namespace etg {

    // The precedence levels of the text form, low to high; the parser's order.
    enum class Precedence : std::uint8_t {
        logicalOr = 1,
        logicalAnd,
        logicalNot,
        comparison,
        additive,
        multiplicative,
        negation,
        primary,
    };

    constexpr Precedence precedenceOf(BinaryOperator binaryOperator) {
        switch (binaryOperator) {
            case BinaryOperator::logicalOr:
                return Precedence::logicalOr;
            case BinaryOperator::logicalAnd:
                return Precedence::logicalAnd;
            case BinaryOperator::equal:
            case BinaryOperator::notEqual:
            case BinaryOperator::less:
            case BinaryOperator::lessOrEqual:
            case BinaryOperator::greater:
            case BinaryOperator::greaterOrEqual:
                return Precedence::comparison;
            case BinaryOperator::add:
            case BinaryOperator::subtract:
            case BinaryOperator::wrappingAdd:
            case BinaryOperator::wrappingSubtract:
                return Precedence::additive;
            default:
                return Precedence::multiplicative;
        }
    }

    inline Precedence precedenceOf(const Expression& expression) {
        if (const auto* binaryOperation = std::get_if<BinaryOperation>(&expression.node)) {
            return precedenceOf(binaryOperation->binaryOperator);
        }
        if (const auto* unaryOperation = std::get_if<UnaryOperation>(&expression.node)) {
            if (unaryOperation->unaryOperator == UnaryOperator::logicalNot) {
                return Precedence::logicalNot;
            }
            return Precedence::negation;
        }
        return Precedence::primary;
    }
}
