#pragma once

// The canonical printer of the text form (END-TRIGGERS-DESIGN.md, 6): two spaces per level, one
// line per statement, spaces around binary operators, the fewest parentheses the precedence needs,
// groups in a fixed order (categories, variables, initial values, triggers). Positions are not
// looked at. So print(parse(text)) == text for canonical text, and parse(print(tree)) has the
// tree's nodes (compareNodes) for any tree whose texts and names the form can carry (comments
// without line breaks, names that are identifiers, a top-level comment before an item of its
// group or at the end).

#include "expression.h"
#include "function_table.h"
#include "trigger.h"
#include "trigger_map.h"

#include <string>

namespace etg {

    class Printer {
      public:
        explicit Printer(const FunctionTable& functionTable = builtInFunctionTable());

        std::string print(const TriggerMap& triggerMap) const;

        std::string print(const Trigger& trigger) const;

        std::string print(const Expression& expression) const;

      private:
        const FunctionTable& functionTable;
    };
}
