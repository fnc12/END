#pragma once

#include "terrain/terrain_shape.h"

#include <cstdint>

namespace end_editor {

    // How far a ground point is from a shape, in integers (1/16 world units; integer_math.h): 0 inside
    // it, else the distance to its edge rounded down. The shape tools weigh a sample by it (full inside,
    // then less over the feather).
    class ShapeDistance {
      public:
        // The point (x, y) in 1/16 world units.
        std::int64_t distance(const TerrainShape& terrainShape, std::int64_t x, std::int64_t y) const;

        // The shape's bounds in 1/16 world units: x0, y0, x1, y1.
        void bounds(const TerrainShape& terrainShape,
                    std::int64_t& x0,
                    std::int64_t& y0,
                    std::int64_t& x1,
                    std::int64_t& y1) const;

      private:
        // From the point to the segment (ax, ay)-(bx, by), all in 1/16 world units.
        std::int64_t segmentDistance(std::int64_t x,
                                     std::int64_t y,
                                     std::int64_t ax,
                                     std::int64_t ay,
                                     std::int64_t bx,
                                     std::int64_t by) const;
    };
}
