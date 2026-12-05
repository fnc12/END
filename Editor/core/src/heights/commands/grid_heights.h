#pragma once

#include <cstdint>
#include <vector>

namespace end_editor {

    // "terrain.heights\t<x0>,<y0>\t<spacing>\t<columns>\t<rows>\t<values>": a grid of heights (world units,
    // comma separated, row by row from the south) whose first point is at (x0, y0) and the others
    // `spacing` world units apart; every sample inside it gets the height interpolated between the four
    // values around it. An AI draws a coarse relief in one call. One undo step.
    struct GridHeights {
        float x0 = 0;
        float y0 = 0;
        float spacing = 0;
        std::int32_t columns = 0;
        std::int32_t rows = 0;
        std::vector<float> values;

        bool operator==(const GridHeights&) const = default;
    };
}
