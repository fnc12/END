#pragma once

#include "polygon_point.h"

#include <string>
#include <vector>

namespace end_editor {

    // "polygon.create\t<name>\t<x,y;x,y;x,y...>": a new polygon trigger (an area for scripts and
    // triggers) with three points or more; "" names it "Area <id>" like WorldBuilder.
    struct CreatePolygonTrigger {
        std::string name;
        std::vector<PolygonPoint> polygonPoints;

        bool operator==(const CreatePolygonTrigger&) const = default;
    };
}
