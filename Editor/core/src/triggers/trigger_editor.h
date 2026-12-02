#pragma once

#include "commands/trigger_edit.h"
#include "predefined_defaults.h"
#include "trigger_edit_result.h"

#include "end_triggers/function_table.h"
#include "end_triggers/trigger_map.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace end_editor {

    // Runs the trigger commands on a tree (MapTriggers gives it a fresh one and keeps it only when
    // the edit is done). One member function per command; each says what it did or why not.
    class TriggerEditor {
      public:
        TriggerEditor(etg::TriggerMap& triggerMap,
                      const etg::FunctionTable& functionTable,
                      const PredefinedDefaults& predefinedDefaults);

        TriggerEditResult edit(AddTriggerCategory&& addTriggerCategory);

        TriggerEditResult edit(RenameTriggerCategory&& renameTriggerCategory);

        TriggerEditResult edit(DeleteTriggerCategory&& deleteTriggerCategory);

        TriggerEditResult edit(AddTrigger&& addTrigger);

        TriggerEditResult edit(RenameTrigger&& renameTrigger);

        TriggerEditResult edit(DeleteTrigger&& deleteTrigger);

        TriggerEditResult edit(MoveTrigger&& moveTrigger);

        TriggerEditResult edit(SetTriggerFlags&& setTriggerFlags);

        TriggerEditResult edit(SetTriggerComment&& setTriggerComment);

        TriggerEditResult edit(SetTriggerText&& setTriggerText);

        TriggerEditResult edit(SetTriggerRunOrder&& setTriggerRunOrder);

        TriggerEditResult edit(SetTriggerSetText&& setTriggerSetText);

        TriggerEditResult edit(AddTriggerLine&& addTriggerLine);

        TriggerEditResult edit(SetTriggerLine&& setTriggerLine);

        TriggerEditResult edit(MoveTriggerLine&& moveTriggerLine);

        TriggerEditResult edit(DeleteTriggerLine&& deleteTriggerLine);

        TriggerEditResult edit(EnableTriggerLine&& enableTriggerLine);

        TriggerEditResult edit(SetTriggerArgument&& setTriggerArgument);

        TriggerEditResult edit(AddTriggerVariable&& addTriggerVariable);

        TriggerEditResult edit(SetTriggerVariable&& setTriggerVariable);

        TriggerEditResult edit(DeleteTriggerVariable&& deleteTriggerVariable);

        TriggerEditResult edit(SetPredefinedInitial&& setPredefinedInitial);

        TriggerEditResult edit(ClearPredefinedInitial&& clearPredefinedInitial);

      private:
        std::optional<std::size_t> triggerIndex(std::string_view name) const;

        etg::Trigger* findTrigger(std::string_view name);

        bool hasCategory(std::string_view name) const;

        std::size_t triggerCount(std::string_view categoryName) const;

        // Where a trigger of the category goes: after its last trigger, else at the end.
        std::size_t categoryEnd(std::string_view categoryName) const;

        // The index in the predefined initial values of the variable with these keys.
        std::optional<std::size_t> initialIndex(const etg::VariableReference& variableReference) const;

        // Every name of a trigger in trigger("...") arguments, and every use of a variable, renamed.
        void renameTriggerReferences(std::string_view name, std::string_view newName);

        void renameVariableReferences(std::string_view name, std::string_view newName);

        etg::TriggerMap& triggerMap;
        const etg::FunctionTable& functionTable;
        const PredefinedDefaults& predefinedDefaults;
    };
}
