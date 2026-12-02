#pragma once

#include "polygon_point.h"

#include <cstdint>
#include <vector>

namespace end_editor {

    // "polygon.points\t<id>\t<x,y;x,y;x,y...>": all its points at once (three or more).
    struct SetPolygonTriggerPoints {
        std::int32_t id = 0;
        std::vector<PolygonPoint> polygonPoints;

        bool operator==(const SetPolygonTriggerPoints&) const = default;
    };
}
