#include "precedence.h"

namespace etg {

    Precedence precedenceOf(const Expression& expression) {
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
