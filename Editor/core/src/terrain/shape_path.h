#pragma once

#include "polygons/commands/polygon_point.h"

#include <vector>

namespace end_editor {

    // "path:<width>;<x>,<y>;<x>,<y>;...": a band `width` world units wide along a line of two points or
    // more (a coast, a ridge, a road of ground): every point nearer than width / 2 to the line is inside.
    struct ShapePath {
        float width = 0;
        std::vector<PolygonPoint> polygonPoints;

        bool operator==(const ShapePath&) const = default;
    };
}
