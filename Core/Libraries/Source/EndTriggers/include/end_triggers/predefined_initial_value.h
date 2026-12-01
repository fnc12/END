#pragma once

#include "expression.h"

namespace etg {

    // A predefined variable's start value at map load (END-TRIGGERS-DESIGN.md 8.5):
    // initial DepositAmount[unit_type("TechOilDerrick")] = 150.
    struct PredefinedInitialValue {
        VariableReference variableReference;
        Expression expression;

        bool operator==(const PredefinedInitialValue&) const = default;
    };
}
