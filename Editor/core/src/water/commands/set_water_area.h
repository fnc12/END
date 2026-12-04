#pragma once

#include "polygons/commands/polygon_point.h"

#include <string>
#include <vector>

namespace end_editor {

    // "water.area\t<name>\t<height>\t<polygon:x,y;x,y;x,y... | rect:x0,y0,x1,y1>": a water area (a
    // polygon trigger with the water flag) of that outline with `height` on every point; the water area
    // of that name gets the outline and the height when there is one, else a new one is made ("" names
    // it "Water Area <id>" like WorldBuilder).
    struct SetWaterArea {
        std::string name;
        float height = 0;
        std::vector<PolygonPoint> polygonPoints;

        bool operator==(const SetWaterArea&) const = default;
    };
}
