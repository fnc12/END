#pragma once

#include "commands/trigger_edit.h"
#include "predefined_defaults.h"
#include "trigger_edit_result.h"

#include "end_map/map_content.h"
#include "end_triggers/function_table.h"
#include "end_triggers/trigger.h"
#include "end_triggers/trigger_map.h"

#include <string>
#include <string_view>

namespace end_editor {

    // The open map's trigger set (END-TRIGGERS-DESIGN.md 12): the tree and its canonical text, which
    // is what an undo step keeps (LayerFiles::triggers) and what the map file's rows are printed
    // from. Every edit works on a fresh tree read from the text; when it is done the tree is printed
    // and read again, so the tree always has the positions of the canonical text (the checker's
    // errors point into it) and a refused edit changes nothing.
    //
    // The editor's set has no top-level comments (the map file has no rows for them): comments live
    // in the triggers, at their start (the trigger's comment) and in their blocks.
    class MapTriggers {
      public:
        explicit MapTriggers(const etg::FunctionTable& functionTable = etg::builtInFunctionTable());

        // The set from its canonical text (an undo step's); "" when it was read, else why not (the
        // set is then empty).
        std::string load(std::string_view text);

        void clear();

        // The canonical text of the whole set ("etg 1" and the groups).
        const std::string& text() const;

        const etg::TriggerMap& triggerMap() const;

        // No categories, variables, initial values or triggers.
        bool empty() const;

        // The trigger tables of an END map (trigger_categories, trigger_variables, triggers,
        // predefined_initials) into the set; "" when they were read, else which row is wrong and why.
        std::string readContent(const end_map::MapContent& mapContent);

        // The set as those tables' rows, positions 0.. in the set's order.
        void writeContent(end_map::MapContent& mapContent) const;

        // One edit. A refused edit changes nothing.
        TriggerEditResult run(TriggerEdit triggerEdit, const PredefinedDefaults& predefinedDefaults);

        // The trigger of this name, nullptr when there is none.
        const etg::Spanned<etg::Trigger>* findTrigger(std::string_view name) const;

        // A trigger's canonical text (what the text view shows and the map file's row holds).
        std::string triggerText(const etg::Trigger& trigger) const;

      private:
        // Prints the tree and reads it back; "" when it became the current set.
        std::string commit(etg::TriggerMap triggerMap);

        const etg::FunctionTable& functionTable;
        etg::TriggerMap currentTriggerMap;
        std::string canonicalText;
    };
}
