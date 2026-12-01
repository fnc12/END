#pragma once

#include "end_triggers/expression.h"
#include "end_triggers/spanned.h"
#include "end_triggers/variable_reference.h"

namespace end_editor {

    // "triggers.initial.clear\t<predefined variable with keys>": back to its default.
    struct ClearPredefinedInitial {
        etg::Spanned<etg::VariableReference> variableReference;
    };
}
