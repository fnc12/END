#pragma once

namespace end_editor::agent {

    // A playable area of the open map (HeightMapData's boundaries): its size in cells, from the
    // border's corner. GET /map/terrain.
    struct TerrainBoundary {
        int x = 0;
        int y = 0;

        bool operator==(const TerrainBoundary&) const = default;
    };
}
