#pragma once

// The table "terrain": The ground height at the middle of a cell of the -replayTraceTerrain grid (meta terrain_cell_size).

#include <cstdint>

namespace replay_trace {

    struct TerrainCellRow {
        std::int64_t gridRow = 0;

        std::int64_t gridColumn = 0;

        std::int64_t x = 0;

        std::int64_t y = 0;

        std::int64_t height = 0;

        bool water = false;

        bool operator==(const TerrainCellRow&) const = default;
    };
}
