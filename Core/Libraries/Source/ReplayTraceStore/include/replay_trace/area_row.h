#pragma once

// The table "areas": A polygon trigger of the map that is not water (an END area).

#include <cstdint>
#include <string>

namespace replay_trace {

    struct AreaRow {
        std::int64_t areaID = 0;

        std::string name;

        bool operator==(const AreaRow&) const = default;
    };
}
