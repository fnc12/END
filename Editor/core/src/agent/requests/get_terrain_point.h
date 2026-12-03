#pragma once

namespace end_editor::agent {

    // GET /map/terrain/at?x=<x>&y=<y>: one point of the terrain, x and y in world units from the
    // playable area's corner.
    struct GetTerrainPoint {
        double x = 0;
        double y = 0;
    };
}
