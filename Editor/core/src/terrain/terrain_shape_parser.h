#pragma once

#include "terrain/terrain_shape.h"

#include <optional>
#include <string_view>
#include <vector>

namespace end_editor {

    // Reads a shape argument (END-TERRAIN-EDITOR-DESIGN.md 4.1): "disc:<x>,<y>,<radius>",
    // "rect:<x0>,<y0>,<x1>,<y1>", "polygon:<x>,<y>;<x>,<y>;<x>,<y>..." (three points or more),
    // "path:<width>;<x>,<y>;<x>,<y>..." (two points or more), world units. None when malformed.
    class TerrainShapeParser {
      public:
        std::optional<TerrainShape> parse(std::string_view text) const;

        // "<x>,<y>" and "<x>,<y>,<z>": the numbers of one point (2 or 3 of them).
        std::optional<std::vector<double>> parseNumbers(std::string_view text) const;
    };
}
