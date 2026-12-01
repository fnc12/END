#pragma once

#include "binary_operator.h"
#include "spanned.h"

#include <memory>

namespace etg {

    struct Expression;

    // a + b, a < b, a and b. The operands are the recursive members, so they are held by
    // std::unique_ptr.
    struct BinaryOperation {
        BinaryOperator binaryOperator = BinaryOperator::add;
        std::unique_ptr<Spanned<Expression>> leftExpression;
        std::unique_ptr<Spanned<Expression>> rightExpression;

        // Compares the operands, not the pointers.
        bool operator==(const BinaryOperation& binaryOperation) const;
    };
}
