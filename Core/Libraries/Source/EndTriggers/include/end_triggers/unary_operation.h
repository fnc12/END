#pragma once

#include "spanned.h"
#include "unary_operator.h"

#include <memory>

namespace etg {

    struct Expression;

    // -x, not x. The operand is the recursive member, so it is held by a std::unique_ptr.
    struct UnaryOperation {
        UnaryOperator unaryOperator = UnaryOperator::negate;
        std::unique_ptr<Spanned<Expression>> expression;

        // Compares the operands, not the pointers.
        bool operator==(const UnaryOperation& unaryOperation) const;
    };
}
