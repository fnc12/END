#pragma once

#include "map_triggers.h"
#include "predefined_variable_key.h"
#include "trigger_preset.h"

#include "storage.h"

#include "end_triggers/error.h"

#include <vector>

namespace end_editor {

    // Writes the open map's trigger set into the store the clients draw (map_trigger_categories,
    // map_triggers, map_trigger_lines, map_trigger_parts, map_trigger_errors,
    // map_trigger_variables, map_predefined_variables, map_trigger_presets), all of it again: a
    // map's set is small. The caller holds the transaction. Returns the number of errors.
    class TriggerPublisher {
      public:
        TriggerPublisher(Storage& storage, const etg::FunctionTable& functionTable);

        int publish(const MapTriggers& mapTriggers,
                    const std::vector<etg::Error>& errors,
                    const std::vector<PredefinedVariableKey>& predefinedVariableKeys,
                    const std::vector<TriggerPreset>& triggerPresets) const;

        // Empties those tables (no map).
        void clear() const;

        // The function table for the pickers (trigger_functions), once.
        void publishFunctions() const;

      private:
        Storage& storage;
        const etg::FunctionTable& functionTable;
    };
}
