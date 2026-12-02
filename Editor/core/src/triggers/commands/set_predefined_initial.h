#pragma once

#include "end_triggers/expression.h"
#include "end_triggers/spanned.h"
#include "end_triggers/variable_reference.h"

namespace end_editor {

    // "triggers.initial.set\t<predefined variable with keys>\t<value>": its start value on this map
    // (END-TRIGGERS-DESIGN.md 8.5), DepositAmount[object_type("TechOilDerrick")] and 150. The value
    // of its default (the INI value) removes the initial value: only what differs is stored.
    struct SetPredefinedInitial {
        etg::Spanned<etg::VariableReference> variableReference;
        etg::Spanned<etg::Expression> expression;
    };
}
