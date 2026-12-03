#pragma once

// The table "area_points": A corner of an area, in order.

#include <cstdint>

namespace replay_trace {

    struct AreaPointRow {
        std::int64_t areaID = 0;

        std::int64_t pointIndex = 0;

        std::int64_t x = 0;

        std::int64_t y = 0;

        bool operator==(const AreaPointRow&) const = default;
    };
}
