#pragma once

// The table "trigger_messages": message.to_all of an END trigger.

#include <cstdint>
#include <string>

namespace replay_trace {

    struct TriggerMessageRow {
        std::int64_t sequence = 0;

        std::int64_t frame = 0;

        std::string text;

        bool operator==(const TriggerMessageRow&) const = default;
    };
}
