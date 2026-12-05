#pragma once

#include "passability/passability_mode.h"
#include "polygons/commands/polygon_point.h"

#include <cstdint>
#include <optional>

namespace end_editor {

    // One mouse stroke of the Passability brush, from the press to the release (one undo step): what it paints,
    // where the brush was last, and the cells it made impassable and passable.
    struct PassabilityStroke {
        PassabilityMode passabilityMode = PassabilityMode::impassable;
        std::optional<PolygonPoint> lastPoint;  // the ground point of the last application
        std::optional<std::int32_t> lastCenterX;
        std::optional<std::int32_t> lastCenterY;
        std::int64_t madeImpassable = 0;
        std::int64_t madePassable = 0;
    };
}
