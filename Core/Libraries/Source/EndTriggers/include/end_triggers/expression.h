#pragma once

#include "binary_operation.h"
#include "boolean_literal.h"
#include "call.h"
#include "fixed_literal.h"
#include "integer_literal.h"
#include "spanned.h"
#include "text_literal.h"
#include "unary_operation.h"
#include "variable_reference.h"

#include <variant>

namespace etg {

    // A value: a literal, a variable, a call or an operation. Where it was written is in the
    // Spanned<Expression> that holds it; its own operands, arguments and keys are Spanned too.
    struct Expression {
        std::variant<IntegerLiteral,
                     FixedLiteral,
                     BooleanLiteral,
                     TextLiteral,
                     VariableReference,
                     Call,
                     UnaryOperation,
                     BinaryOperation>
            node;

        bool operator==(const Expression&) const = default;
    };
}
