#pragma once

// The table "trigger_errors": An END trigger runtime error, as the game reports it (once per trigger and kind).

#include <cstdint>
#include <string>

namespace replay_trace {

    struct TriggerErrorRow {
        std::int64_t sequence = 0;

        std::int64_t frame = 0;

        std::string message;

        bool operator==(const TriggerErrorRow&) const = default;
    };
}
