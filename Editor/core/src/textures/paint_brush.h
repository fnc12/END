#pragma once

#include "heights/brush_shape.h"
#include "polygons/commands/polygon_point.h"
#include "terrain/map_terrain.h"

#include <cstdint>
#include <functional>

namespace end_editor {

    // The cells a paint brush covers (WorldBuilder's TileTool and BigTileTool): `width` cells across
    // centered on Tool::getCenterIndex's cell (an even width on the corner between cells), the square's
    // cells, or for a round brush those whose middle is within half the width of the brush's middle (plus
    // calcRoundBlendFactor's CLOSE_ENOUGH, 0.05 cell), in 1/256 of a cell.
    class PaintBrush {
      public:
        // Each cell inside the map, column by column like TileTool's loops (x outer, y inner).
        void forEachCell(const MapTerrain& terrain,
                         BrushShape brushShape,
                         std::int32_t width,
                         std::int32_t centerX,
                         std::int32_t centerY,
                         const std::function<void(std::int32_t, std::int32_t)>& visit) const;
    };
}
