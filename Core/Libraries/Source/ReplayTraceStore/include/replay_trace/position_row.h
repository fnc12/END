#pragma once

// The table "positions": -replayTracePositions: an object that moved since its previous position.

#include <cstdint>

namespace replay_trace {

    struct PositionRow {
        std::int64_t frame = 0;

        std::int64_t objectID = 0;

        std::int64_t x = 0;

        std::int64_t y = 0;

        bool operator==(const PositionRow&) const = default;
    };
}
