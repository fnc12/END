#pragma once

#include <cstdint>

namespace end_editor {

    // A cliff info while CliffTextureMapper works it out: WorldBuilder's TCliffInfo with its fields by name
    // (corner 0 at the cell's (x, y), 1 at (x + 1, y), 2 at (x + 1, y + 1), 3 at (x, y + 1)); MapCliffInfo
    // is the same record as the file holds it.
    struct CliffCorners {
        std::int32_t tile = 0;
        float u0 = 0;
        float v0 = 0;
        float u1 = 0;
        float v1 = 0;
        float u2 = 0;
        float v2 = 0;
        float u3 = 0;
        float v3 = 0;
        bool flip = false;
        bool mutant = false;

        bool operator==(const CliffCorners&) const = default;
    };
}
