#pragma once

#include "model/map_polygon_trigger.h"
#include "storage.h"

#include <cstdint>
#include <vector>

namespace end_editor::client {

    // The polygon triggers and the water areas, when an edit, undo or redo changed them.
    struct PolygonTriggersChange {
        std::vector<MapPolygonTrigger> polygonTriggers;
        std::vector<MapWaterRow> water;
        std::int64_t revision = 0;
    };
}
