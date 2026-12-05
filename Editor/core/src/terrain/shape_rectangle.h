#pragma once

namespace end_editor {

    // "rect:<x0>,<y0>,<x1>,<y1>": a rectangle along the map's axes (world units), corners in any order;
    // kept with x0 <= x1 and y0 <= y1.
    struct ShapeRectangle {
        float x0 = 0;
        float y0 = 0;
        float x1 = 0;
        float y1 = 0;

        bool operator==(const ShapeRectangle&) const = default;
    };
}
