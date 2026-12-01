#pragma once

#include "expression.h"
#include "spanned.h"

#include <vector>

namespace etg {

    struct Action;

    // if condition { then actions } else { else actions }. The action lists are the recursion.
    struct IfThenElse {
        Spanned<Expression> conditionExpression;
        std::vector<Spanned<Action>> thenActions;
        std::vector<Spanned<Action>> elseActions;

        bool operator==(const IfThenElse& ifThenElse) const;
    };
}
