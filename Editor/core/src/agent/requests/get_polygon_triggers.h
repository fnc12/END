#pragma once

#include <string>

namespace end_editor::agent {

    // GET /map/polygons[?search=<text>]: the open map's polygon triggers with their points; `search`:
    // those whose name has the text (no case).
    struct GetPolygonTriggers {
        std::string search;
    };
}
