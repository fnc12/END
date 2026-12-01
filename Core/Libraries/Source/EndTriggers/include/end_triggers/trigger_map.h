#pragma once

// The END trigger document (docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md, 5.2): what a map's
// triggers say, as a tree of typed values. It is passive: no runtime state lives here (that is the
// process, a later phase), and no source positions either (those are beside it, in Spanned). Closed
// sets are std::variant of typed structs; the only std::unique_ptr are the recursive operands of
// UnaryOperation and BinaryOperation, the other recursion goes through containers. Names, not
// pointers, inside the tree (variables, triggers, areas, object types); function names are resolved
// to a FunctionId once, by the parser.

#include "category.h"
#include "comment.h"
#include "format_version.h"
#include "predefined_initial_value.h"
#include "trigger.h"
#include "variable.h"

#include <cstdint>
#include <variant>
#include <vector>

namespace etg {

    // A whole trigger set: its groups in the order the text prints them. A comment at the top level
    // belongs to the group of the item after it; comments at the end of the text are in triggers.
    struct TriggerMap {
        std::uint32_t formatVersion = etg::formatVersion;
        std::vector<std::variant<Category, Comment>> categories;
        std::vector<std::variant<Variable, Comment>> variables;
        std::vector<std::variant<PredefinedInitialValue, Comment>> predefinedInitialValues;
        std::vector<std::variant<Trigger, Comment>> triggers;

        bool operator==(const TriggerMap&) const = default;
    };
}
