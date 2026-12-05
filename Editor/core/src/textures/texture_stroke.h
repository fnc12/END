#pragma once

#include "polygons/commands/polygon_point.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace end_editor {

    // One mouse stroke of the paint tool, from the press to the release (one undo step): the texture, the
    // cells painted in order (autoBlendOut starts from them at the release), where the brush was last.
    struct TextureStroke {
        std::string texture;
        std::vector<std::size_t> paintedCells;
        std::vector<std::uint8_t> paintedMask;  // width x height, 1 painted
        std::optional<PolygonPoint> lastPoint;  // the ground point of the last application
        std::optional<std::int32_t> lastCenterX;
        std::optional<std::int32_t> lastCenterY;
    };
}
