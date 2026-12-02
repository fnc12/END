#pragma once

#include "predefined_defaults.h"

#include "ini_objects.h"

#include "end_triggers/expression.h"
#include "end_triggers/function_table.h"

#include <functional>
#include <string_view>

namespace end_editor {

    // The editor's predefined defaults: DepositAmount[object_type("X")] is X's INI DepositAmount as it
    // is on the open map (its map.ini over the game's), what the engine copies into its live
    // deposit table at map load (END-TRIGGERS-DESIGN.md 8.2).
    class MapPredefinedDefaults : public PredefinedDefaults {
      public:
        MapPredefinedDefaults(std::function<const ObjectInfo*(std::string_view)> findObject,
                              const etg::FunctionTable& functionTable);

        std::optional<std::int32_t> defaultValue(const etg::VariableReference& variableReference) const override;

      private:
        std::function<const ObjectInfo*(std::string_view)> findObject;
        const etg::FunctionTable& functionTable;
    };
}
