#pragma once

#include <cstdint>

namespace end_editor::agent {

    // GET /map/polygons/<id>: one polygon trigger by its id in the map.
    struct GetPolygonTrigger {
        std::int64_t id = 0;
    };
}
