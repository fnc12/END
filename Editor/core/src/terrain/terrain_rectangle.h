#pragma once

#include <cstdint>

namespace end_editor {

    // A rectangle of a MapTerrain's samples and cells (the same grid): x0 <= x < x1, y0 <= y < y1.
    struct TerrainRectangle {
        std::int32_t x0 = 0;
        std::int32_t y0 = 0;
        std::int32_t x1 = 0;
        std::int32_t y1 = 0;

        bool operator==(const TerrainRectangle&) const = default;
    };
}
