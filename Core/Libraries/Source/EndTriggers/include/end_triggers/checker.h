#pragma once

// The checker (END-TRIGGERS-DESIGN.md, 5.4): every type error is a compile error. It runs in the
// editor on every edit and in the engine at map load. It checks names (categories, triggers,
// variables, predefined variables, and through MapNames the map's areas, object types and string
// labels), types against the function table, the kinds of lines (events are events, actions are
// actions), constant arguments and their ranges, event responses (used only where every event of
// the trigger gives them), the map's game, and folds constant expressions with the trap rules
// (arithmetic.h): 2147483647 + 1, x / 0 with a constant zero and INT32_MIN / -1 are errors here,
// with the message the runtime would give. Disabled triggers are checked too; a commented-out line
// is a comment and is not.

#include "check_options.h"
#include "error.h"
#include "trigger_map.h"

#include <vector>

namespace etg {

    class Checker {
      public:
        // The errors in file order (empty: the set compiles). Each error is at the position of the
        // Spanned node it is about: where it was written in a parsed text, 0 in a tree built in code.
        std::vector<Error> check(const TriggerMap& triggerMap, const CheckOptions& checkOptions = {}) const;
    };
}
