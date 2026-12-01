#pragma once

#include "function_id.h"

#include <vector>

namespace etg {

    struct Expression;

    // A call of a function of the table: an event, a value or an action.
    struct Call {
        FunctionId functionId = 0;
        std::vector<Expression> arguments;

        bool operator==(const Call& call) const;
    };
}
