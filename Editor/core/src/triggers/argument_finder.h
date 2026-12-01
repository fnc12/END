#pragma once

#include "argument_path.h"

#include "end_triggers/trigger.h"

#include <string>
#include <variant>

namespace end_editor {

    // The expression an argument path leads to in a trigger (argument_path.h), or a set line's
    // variable (its "variable" step), to be replaced in place; the reason when the path leads
    // nowhere.
    class ArgumentFinder {
      public:
        using Slot = std::variant<etg::Expression*, etg::VariableReference*>;

        std::variant<Slot, std::string> find(etg::Trigger& trigger, const ArgumentPath& argumentPath) const;
    };
}
