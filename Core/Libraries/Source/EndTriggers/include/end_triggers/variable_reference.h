#pragma once

#include "spanned.h"

#include <string>
#include <vector>

namespace etg {

    struct Expression;

    // A user variable (no keys) or a predefined variable with its keys: DepositAmount[type].
    struct VariableReference {
        std::string name;
        std::vector<Spanned<Expression>> keys;

        bool operator==(const VariableReference& variableReference) const;
    };
}
