#pragma once

// The table "trigger_states": An END trigger's state changed: on, off, failed, disabled (every trigger at the start).

#include <cstdint>
#include <string>

namespace replay_trace {

    struct TriggerStateRow {
        std::int64_t sequence = 0;

        std::int64_t frame = 0;

        std::string triggerName;

        std::string state;

        bool operator==(const TriggerStateRow&) const = default;
    };
}
