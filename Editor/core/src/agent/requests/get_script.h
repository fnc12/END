#pragma once

#include <cstdint>

namespace end_editor::agent {

    // GET /map/scripts/<id>: one script or group with its lines and hints.
    struct GetScript {
        std::int64_t id = 0;
    };
}
