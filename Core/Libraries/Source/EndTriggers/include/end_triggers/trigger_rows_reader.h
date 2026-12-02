#pragma once

// The trigger tables of an END map file (trigger_categories, trigger_variables, triggers,
// predefined_initials, END-TRIGGERS-DESIGN.md 12.5) into a trigger set, for the editor and the
// engine. Each row's text is parsed on its own, so a trigger's positions are in its own text (line 1
// is its "trigger" line). A row that does not parse, a type name that is no type, an initial value
// row whose variable is not a variable, or a trigger whose columns disagree with its text is refused
// with the row and where.

#include "function_table.h"
#include "trigger_map.h"

#include "end_map/map_content.h"

#include <string>
#include <variant>

namespace etg {

    class TriggerRowsReader {
      public:
        explicit TriggerRowsReader(const FunctionTable& functionTable = builtInFunctionTable());

        // The set, or why a row is refused: trigger "Oil income" (row 2): 3:14: message.
        std::variant<TriggerMap, std::string> read(const end_map::MapContent& mapContent) const;

        // Whether the content has any trigger rows at all (a converted EA map has none).
        bool hasTriggerRows(const end_map::MapContent& mapContent) const;

      private:
        const FunctionTable& functionTable;
    };
}
