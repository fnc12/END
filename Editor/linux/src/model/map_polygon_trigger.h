#pragma once

#include "storage.h"

#include <array>
#include <vector>

namespace end_editor::client {

    // A polygon trigger of the open map (map_polygons) with its points in order (map_polygon_points).
    struct MapPolygonTrigger {
        MapPolygonRow mapPolygonRow;
        std::vector<MapPolygonPointRow> points;

        // The middle of its bounds, world units.
        std::array<float, 2> center() const;
    };
}
