#pragma once

#include "expression.h"
#include "spanned.h"

namespace etg {

    // set Variable = expression.
    struct SetVariable {
        Spanned<VariableReference> variableReference;
        Spanned<Expression> expression;

        bool operator==(const SetVariable&) const = default;
    };
}
