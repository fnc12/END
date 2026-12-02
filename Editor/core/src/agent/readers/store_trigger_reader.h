#pragma once

#include "agent/readers/trigger_reader.h"
#include "storage.h"

namespace end_editor::agent {

    // TriggerReader over the core's store (map_trigger_*, trigger_functions), with sqlite_orm.
    class StoreTriggerReader : public TriggerReader {
      public:
        explicit StoreTriggerReader(Storage& storage);

        TriggerOverview triggerOverview() const override;

        std::optional<TriggerDetail> triggerDetail(std::string_view name) const override;

        std::vector<TriggerFunction> triggerFunctions(std::string_view search) const override;

      private:
        Storage& storage;
    };
}
