#pragma once

// The table "ranks": A player reached a rank level.

#include <cstdint>

namespace replay_trace {

    struct RankRow {
        std::int64_t sequence = 0;

        std::int64_t frame = 0;

        std::int64_t playerIndex = 0;

        std::int64_t rankLevel = 0;

        bool operator==(const RankRow&) const = default;
    };
}
