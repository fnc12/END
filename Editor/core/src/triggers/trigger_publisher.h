#pragma once

#include "map_triggers.h"
#include "predefined_variable_key.h"
#include "trigger_preset.h"

#include "play/play_trigger_error.h"
#include "storage.h"

#include "end_triggers/error.h"
#include "end_triggers/function_entry.h"
#include "end_triggers/function_kind.h"

#include <vector>

namespace end_editor {

    // Writes the open map's trigger set into the store the clients draw (map_trigger_categories,
    // map_triggers, map_trigger_lines, map_trigger_parts, map_trigger_errors,
    // map_trigger_variables, map_predefined_variables, map_trigger_presets) and the last test play's
    // runtime errors (map_trigger_run_errors, and the failed marks of the triggers and lines they
    // name), all of it again: a map's set is small. The caller holds the transaction. Returns the
    // number of the checker's errors.
    class TriggerPublisher {
      public:
        TriggerPublisher(Storage& storage, const etg::FunctionTable& functionTable);

        int publish(const MapTriggers& mapTriggers,
                    const std::vector<etg::Error>& errors,
                    const std::vector<PredefinedVariableKey>& predefinedVariableKeys,
                    const std::vector<TriggerPreset>& triggerPresets,
                    const std::vector<PlayTriggerError>& playTriggerErrors) const;

        // Empties those tables (no map).
        void clear() const;

        // The function table for the pickers (trigger_functions), once.
        void publishFunctions() const;

      private:
        // One row of the function table's pickers: the entry as this kind (a call usable as an action is published
        // as a call and as an action).
        void publishFunction(const etg::FunctionEntry& functionEntry, etg::FunctionKind functionKind) const;

        Storage& storage;
        const etg::FunctionTable& functionTable;
    };
}
