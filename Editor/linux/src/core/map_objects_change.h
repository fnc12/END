#pragma once

#include "storage.h"

#include <cstdint>
#include <vector>

namespace end_editor::client {

    // The placed objects and the links between them after an edit, undo or redo.
    struct MapObjectsChange {
        std::vector<MapObjectRow> objects;
        std::vector<MapLinkRow> links;
        std::int64_t revision = 0;
    };
}
