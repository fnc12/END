#pragma once

#include "polygons/commands/polygon_point.h"

#include <array>

namespace end_editor {

    // Where the start positions of a new map go (and those map.starts adds): on an ellipse around the
    // middle of the playable area, 0.35 of its width and height from the middle, the first in the south
    // west and the others clockwise at equal angles (two face each other across the map). The engine has
    // no rule for this (WorldBuilder places none); it is the editor's starting layout, moved afterwards.
    class StartPositionRing {
      public:
        // Start position `start` (1..count) of `count`; `playable` is x0, y0, x1, y1 in world units. Whole
        // world units.
        PolygonPoint position(int start, int count, const std::array<float, 4>& playable) const;
    };
}
