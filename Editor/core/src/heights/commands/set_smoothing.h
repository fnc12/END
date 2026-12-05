#pragma once

#include <cstdint>

namespace end_editor {

    // "terrain.smoothing\t<rate>[\t<radius>]": the smooth tool's rate (1..10) and the radius of samples it
    // averages (1..5), WorldBuilder's feather options.
    struct SetSmoothing {
        std::int32_t rate = 2;
        std::int32_t radius = 1;

        bool operator==(const SetSmoothing&) const = default;
    };
}
