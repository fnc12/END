#pragma once

#include "expression.h"
#include "spanned.h"

namespace etg {

    // A predefined variable's start value at map load (END-TRIGGERS-DESIGN.md 8.5):
    // initial DepositAmount[object_type("TechOilDerrick")] = 150.
    struct PredefinedInitialValue {
        Spanned<VariableReference> variableReference;
        Spanned<Expression> expression;

        bool operator==(const PredefinedInitialValue&) const = default;
    };
}
