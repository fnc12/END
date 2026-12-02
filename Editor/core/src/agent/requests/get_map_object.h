#pragma once

#include <cstdint>

namespace end_editor::agent {

    // GET /map/objects/<id>: one object with its properties.
    struct GetMapObject {
        std::int64_t id = 0;
    };
}
