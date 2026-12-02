#pragma once

#include "end_triggers/variable_reference.h"

#include <cstdint>
#include <optional>

namespace end_editor {

    // Where a predefined variable's value comes from at map load (END-TRIGGERS-DESIGN.md 8.1): for
    // DepositAmount[object_type("X")] the INI DepositAmount of X on this map. Purple (12.1) and the
    // rule "only an initial value that differs is stored" compare with it. This one knows none;
    // the editor's (MapPredefinedDefaults) reads the game data and the map's INI layer.
    class PredefinedDefaults {
      public:
        virtual ~PredefinedDefaults() = default;

        // None when the variable or its keys are unknown (or the keys are not constants).
        virtual std::optional<std::int32_t> defaultValue(const etg::VariableReference& variableReference) const;
    };
}
