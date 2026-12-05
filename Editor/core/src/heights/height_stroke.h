#pragma once

#include "heights/height_tool.h"
#include "terrain/terrain_rectangle.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace end_editor {

    // One mouse stroke of a height tool, from the press to the release (one undo step): what WorldBuilder's
    // tools copy at mouseDown. `original` is the heights as they were (the plateau brush and the smoothing
    // read them: m_htMapFeatherCopy), `rates` how much of the average each sample has taken so far (the
    // feather tool's m_htMapRateCopy), `passability` the bits as they were (for the note of what changed).
    struct HeightStroke {
        HeightTool heightTool = HeightTool::raise;
        std::vector<std::uint8_t> original;
        // Smooth: the heights at the press (`original` starts again from the heights of the moment when a
        // sample has taken the whole average).
        std::vector<std::uint8_t> pressed;
        std::vector<std::uint8_t> passability;
        std::vector<std::uint8_t> rates;
        // The brush's center at the last application (the plateau brush skips the same cell again).
        std::optional<std::int32_t> lastCenterX;
        std::optional<std::int32_t> lastCenterY;
        // When raise and lower last applied (milliseconds of the editor's clock; at most one per 60 ms).
        std::optional<std::int64_t> lastTime;
        // The samples and cells changed so far, none yet.
        std::optional<TerrainRectangle> changedTerrainRectangle;
    };
}
