#pragma once

#include "agent/model/predefined_variable.h"
#include "agent/model/trigger_category.h"
#include "agent/model/trigger_set_error.h"
#include "agent/model/trigger_run_error.h"
#include "agent/model/trigger_summary.h"
#include "agent/model/trigger_variable.h"

#include <vector>

namespace end_editor::agent {

    // GET /map/triggers: the map's END triggers (END-TRIGGERS-DESIGN.md 12.2).
    struct TriggerOverview {
        std::vector<TriggerCategory> triggerCategories;
        std::vector<TriggerSummary> triggerSummaries;
        std::vector<TriggerVariable> triggerVariables;
        std::vector<PredefinedVariable> predefinedVariables;
        std::vector<TriggerSetError> triggerSetErrors;
        // The last test play's runtime errors (END-TRIGGERS-DESIGN.md 10.3).
        std::vector<TriggerRunError> triggerRunErrors;

        bool operator==(const TriggerOverview&) const = default;
    };
}
