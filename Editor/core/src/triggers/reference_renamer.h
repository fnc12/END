#pragma once

#include "end_triggers/function_id.h"
#include "end_triggers/trigger_map.h"

#include <optional>
#include <string_view>

namespace end_editor {

    // Renames what a rename of a trigger or a variable changes in the rest of the set (names, not
    // pointers, are in the tree): trigger("Old") arguments, and every use of a variable (its set
    // lines and its reads, at any depth, in every trigger, variable and initial value).
    class ReferenceRenamer {
      public:
        // `triggerFunctionId`: the table's trigger("...") function; none renames nothing.
        void renameTrigger(etg::TriggerMap& triggerMap,
                           std::optional<etg::FunctionId> triggerFunctionId,
                           std::string_view name,
                           std::string_view newName) const;

        void renameVariable(etg::TriggerMap& triggerMap, std::string_view name, std::string_view newName) const;
    };
}
