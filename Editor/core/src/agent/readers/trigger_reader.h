#pragma once

#include "agent/model/trigger_detail.h"
#include "agent/model/trigger_function.h"
#include "agent/model/trigger_overview.h"

#include <optional>
#include <string_view>
#include <vector>

namespace end_editor::agent {

    // Reads the open map's END triggers and the trigger function table.
    class TriggerReader {
      public:
        virtual ~TriggerReader() = default;

        virtual TriggerOverview triggerOverview() const = 0;

        // None when the map has no trigger of that name.
        virtual std::optional<TriggerDetail> triggerDetail(std::string_view name) const = 0;

        // The functions whose id, name, category, phrase or hint has `search` (without case).
        virtual std::vector<TriggerFunction> triggerFunctions(std::string_view search) const = 0;
    };
}
