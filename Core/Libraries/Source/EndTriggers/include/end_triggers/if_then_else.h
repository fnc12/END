#pragma once

#include "expression.h"

#include <vector>

namespace etg {

    struct Action;

    // if condition { then actions } else { else actions }. The action lists are the recursion.
    struct IfThenElse {
        Expression conditionExpression;
        std::vector<Action> thenActions;
        std::vector<Action> elseActions;

        bool operator==(const IfThenElse& ifThenElse) const;
    };
}
