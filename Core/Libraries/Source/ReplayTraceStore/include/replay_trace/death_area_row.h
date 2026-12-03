#pragma once

// The table "death_areas": An area that contained the position of a death.

#include <cstdint>

namespace replay_trace {

    struct DeathAreaRow {
        std::int64_t objectID = 0;

        std::int64_t areaID = 0;

        bool operator==(const DeathAreaRow&) const = default;
    };
}
