#pragma once

#include "polygons/commands/polygon_point.h"

#include <string>

namespace end_editor {

    // WorldBuilder's water fill as text, "water.fill\t<name>\t<x>,<y>\t<height>[\t<spacing>]": a water
    // area whose outline is traced where water of `height` meets the terrain around the point, its
    // points about `spacing` world units apart (WorldBuilder's default 20). Made, or the outline and the
    // height of the water area of that name replaced, like water.area.
    struct FillWaterArea {
        std::string name;
        PolygonPoint polygonPoint;
        float height = 0;
        float spacing = 20;

        bool operator==(const FillWaterArea&) const = default;
    };
}
