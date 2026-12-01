#pragma once

// The checker (END-TRIGGERS-DESIGN.md, 5.4): every type error is a compile error. It runs in the
// editor on every edit and in the engine at map load. It checks names (categories, triggers,
// variables, predefined variables, and through MapNames the map's areas, object types and string
// labels), types against the function table, the kinds of lines (events are events, actions are
// actions), constant arguments and their ranges, event responses (used only where every event of
// the trigger gives them), the map's game, and folds constant expressions with the trap rules
// (arithmetic.h): 2147483647 + 1, x / 0 with a constant zero and INT32_MIN / -1 are errors here,
// with the message the runtime would give. Every line is checked, disabled ones included.

#include "errors.h"
#include "function_table.h"
#include "model.h"

#include <string_view>
#include <vector>

namespace etg {

    // The names of the map the triggers are for. The default knows nothing and accepts every name
    // (a trigger set checked on its own).
    class MapNames {
      public:
        virtual ~MapNames() = default;
        virtual bool hasArea(std::string_view name) const;
        virtual bool hasUnitType(std::string_view name) const;
        virtual bool hasLabel(std::string_view label) const;
    };

    struct CheckOptions {
        Game game = Game::zeroHour;
        const MapNames* names = nullptr;  // null: every name exists
        const FunctionTable* table = nullptr;  // null: the built-in table
    };

    // The errors in file order (empty: the set compiles).
    std::vector<Error> check(const TriggerMap& map, const CheckOptions& options = {});
}
