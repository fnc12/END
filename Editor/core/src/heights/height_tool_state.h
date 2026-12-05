#pragma once

#include "heights/brush_shape.h"

#include <cstdint>

namespace end_editor {

    // The height tools' settings (a part of MapEditor::State, the map_editor row). The brush is in whole
    // samples (cells) like WorldBuilder's, heights in steps of MAP_HEIGHT_SCALE (0.625 world units); the
    // defaults are WorldBuilder's (WorldBuilder.cpp: the brush tool 3 wide, feather 3, height 16; the
    // mound tool 3 wide, feather 3, height 3; the feather tool rate 2, radius 1; RampOptions 20 a side).
    struct HeightToolState {
        BrushShape brushShape = BrushShape::round;
        std::int32_t width = 3;  // samples, 1..51 (brushoptions.h MAX_BRUSH_SIZE)
        std::int32_t feather = 3;  // samples, 0..20 (MAX_FEATHER)
        std::int32_t strength = 3;  // raise and lower: steps per application, 1..21 (MAX_MOUND_HEIGHT)
        std::int32_t target = 16;  // plateau: the height, steps 0..255
        std::int32_t smoothRate = 2;  // smooth: 1..10 (FeatherOptions MAX_RATE)
        std::int32_t smoothRadius = 1;  // smooth: samples averaged around, 1..5 (MAX_RADIUS)
        float rampWidth = 40;  // ramp: the whole band, world units (WorldBuilder's 20 on each side)

        bool operator==(const HeightToolState&) const = default;
    };
}
