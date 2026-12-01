#pragma once

#include <string>
#include "end_triggers/expression.h"
#include "end_triggers/spanned.h"
#include "end_triggers/value_type.h"

namespace end_editor {

    // "triggers.variable.add\t<name>\t<type>\t<initial value>": a variable of the map.
    struct AddTriggerVariable {
        std::string name;
        etg::ValueType valueType = etg::ValueType::integer;
        etg::Spanned<etg::Expression> initialExpression;
    };
}
