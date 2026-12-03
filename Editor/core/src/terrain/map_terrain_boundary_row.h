#pragma once

#include <cstdint>

namespace end_editor {

    // map_terrain_boundaries: the open map's playable areas (HeightMapData's boundaries, in cells from
    // the border's corner), in file order; the game plays in position 0.
    struct MapTerrainBoundaryRow {
        std::int64_t id = 0;
        int position = 0;
        int x = 0;
        int y = 0;
    };
}
