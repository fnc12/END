#pragma once

#include <string>
#include "end_triggers/expression.h"
#include "end_triggers/spanned.h"
#include "end_triggers/value_type.h"

namespace end_editor {

    // "triggers.variable.set\t<name>\t<new name>\t<type>\t<initial value>": the uses of the
    // variable are renamed too.
    struct SetTriggerVariable {
        std::string name;
        std::string newName;
        etg::ValueType valueType = etg::ValueType::integer;
        etg::Spanned<etg::Expression> initialExpression;
    };
}
