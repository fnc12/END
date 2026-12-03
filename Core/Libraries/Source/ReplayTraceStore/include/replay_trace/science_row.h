#pragma once

// The table "sciences": A player got a science (bought, granted or given by a rank).

#include <cstdint>
#include <string>

namespace replay_trace {

    struct ScienceRow {
        std::int64_t sequence = 0;

        std::int64_t frame = 0;

        std::int64_t playerIndex = 0;

        std::string science;

        bool operator==(const ScienceRow&) const = default;
    };
}
