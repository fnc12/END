#pragma once

#include "polygons/commands/polygon_point.h"

#include <vector>

namespace end_editor {

    // "polygon:<x>,<y>;<x>,<y>;...": an outline of three points or more (world units); inside by the
    // even-odd rule, like a polygon trigger (PolygonTrigger::pointInTrigger).
    struct ShapePolygon {
        std::vector<PolygonPoint> polygonPoints;

        bool operator==(const ShapePolygon&) const = default;
    };
}
