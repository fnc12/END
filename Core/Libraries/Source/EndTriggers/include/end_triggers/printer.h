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

        // The text of one line's parts, without indentation or line break (the editor shows and
        // edits lines one by one): a call (an event or an action), a variable with its keys, a
        // comment ("// text").
        std::string print(const Call& call) const;

        std::string print(const VariableReference& variableReference) const;

        std::string print(const Comment& comment) const;

      private:
        const FunctionTable& functionTable;
    };
}
