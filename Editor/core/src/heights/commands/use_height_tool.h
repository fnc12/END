#pragma once

#include "heights/height_tool.h"

namespace end_editor {

    // "terrain.tool\t<raise|lower|plateau|smooth|ramp>": a height tool. A press on the ground starts a
    // stroke (the brush applied where the mouse goes until the release, one undo step); the ramp's press
    // and release are its two ends.
    struct UseHeightTool {
        HeightTool heightTool = HeightTool::raise;

        bool operator==(const UseHeightTool&) const = default;
    };
}
