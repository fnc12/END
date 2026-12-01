#pragma once

#include "binary_operation.h"
#include "boolean_literal.h"
#include "call.h"
#include "integer_literal.h"
#include "text_literal.h"
#include "unary_operation.h"
#include "variable_reference.h"

#include <variant>

namespace etg {

    // A value: a literal, a variable, a call or an operation. Only what it says: where it was
    // written is in the parser's Spanned (spanned.h).
    struct Expression {
        std::variant<IntegerLiteral,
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
