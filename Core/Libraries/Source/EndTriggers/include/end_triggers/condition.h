#pragma once

#include "expression.h"

namespace etg {

    // A line of a conditions block: a boolean expression. A trigger's conditions are AND-ed. The
    // span of its Spanned<Condition> is the expression's.
    struct Condition {
        Expression expression;

        bool operator==(const Condition&) const = default;
    };
}
