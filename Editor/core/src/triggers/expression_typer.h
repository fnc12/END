#pragma once

#include "end_triggers/expression.h"
#include "end_triggers/function_table.h"
#include "end_triggers/trigger_map.h"
#include "end_triggers/value_type.h"

#include <optional>

namespace end_editor {

    // The type an expression has, for the editor's argument dialog (what a slot next to it must
    // be); none when it cannot be told (an unknown name). The checker is what says it is wrong.
    class ExpressionTyper {
      public:
        ExpressionTyper(const etg::TriggerMap& triggerMap, const etg::FunctionTable& functionTable);

        std::optional<etg::ValueType> typeOf(const etg::Expression& expression) const;

        std::optional<etg::ValueType> typeOf(const etg::VariableReference& variableReference) const;

      private:
        const etg::TriggerMap& triggerMap;
        const etg::FunctionTable& functionTable;
    };
}
