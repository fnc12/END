#pragma once

#include "model/map_trigger_line.h"
#include "storage.h"

#include <cstdint>
#include <vector>

namespace end_editor::client {

    // The open map's END triggers as the core wrote them into the store: the categories, the triggers in their run
    // order, their lines and parts, the checker's errors, the last test play's runtime errors, the variables, the
    // predefined variables, the argument presets, the function table and the last Apply's answer. What the Triggers
    // pane shows.
    struct MapTriggers {
        std::int64_t revision = -1;
        int errorTotal = 0;
        std::vector<MapTriggerCategoryRow> categories;
        std::vector<MapTriggerRow> triggers;
        std::vector<MapTriggerLine> lines;
        std::vector<MapTriggerErrorRow> errors;
        std::vector<MapTriggerRunErrorRow> runErrors;
        std::vector<MapTriggerVariableRow> variables;
        std::vector<MapPredefinedVariableRow> predefined;
        std::vector<MapTriggerPresetRow> presets;
        std::vector<TriggerFunctionRow> functions;
        MapTriggerApplyRow apply;
    };
}
