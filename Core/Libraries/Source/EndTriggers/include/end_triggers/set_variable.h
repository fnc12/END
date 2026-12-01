#pragma once

#include "expression.h"

namespace etg {

    // set Variable = expression.
    struct SetVariable {
        VariableReference variableReference;
        Expression expression;

        bool operator==(const SetVariable&) const = default;
    };
}
