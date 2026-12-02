#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace end_editor::agent {

    // A polygon trigger of the open map (map_polygons with its points): GET /map/polygons. `id` is its
    // id in the map (m_triggerID), what the polygon.* commands take.
    struct PolygonTrigger {
        std::int64_t id = 0;
        std::string name;
        std::string kind;  // "area", "water", "river"
        bool water = false;
        bool river = false;
        int riverStart = 0;
        std::string layer;
        bool added = false;
        bool changed = false;
        std::vector<std::array<int, 3>> points;  // x, y, z (whole world units)

        bool operator==(const PolygonTrigger&) const = default;
    };
}
