#pragma once

// The table "removals": An object left the world without dying (sold, removed by a script, ...).

#include <cstdint>

namespace replay_trace {

    struct RemovalRow {
        std::int64_t objectID = 0;

        std::int64_t sequence = 0;

        std::int64_t frame = 0;

        bool operator==(const RemovalRow&) const = default;
    };
}
