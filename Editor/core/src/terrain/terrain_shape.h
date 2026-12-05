#pragma once

#include "terrain/shape_disc.h"
#include "terrain/shape_path.h"
#include "terrain/shape_polygon.h"
#include "terrain/shape_rectangle.h"

#include <variant>

namespace end_editor {

    // Where a shape command of the terrain works (END-TERRAIN-EDITOR-DESIGN.md 4.1): one argument,
    // "disc:...", "rect:...", "polygon:..." or "path:...", read by TerrainShapeParser.
    using TerrainShape = std::variant<ShapeDisc, ShapeRectangle, ShapePolygon, ShapePath>;
}
