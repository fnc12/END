#pragma once

#include "heights/brush_shape.h"

namespace end_editor {

    // "terrain.brush\t<round|square>\t<width>\t<feather>": the brush of the height tools, its width and
    // feather in world units (rounded to whole samples of 10: width 10..510, feather 0..200, WorldBuilder's
    // 1..51 and 0..20 samples).
    struct SetHeightBrush {
        BrushShape brushShape = BrushShape::round;
        float width = 30;
        float feather = 30;

        bool operator==(const SetHeightBrush&) const = default;
    };
}
