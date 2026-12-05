#pragma once

namespace end_editor {

    // The height tools ("terrain.tool\t<raise|lower|plateau|smooth|ramp>"), WorldBuilder's: raise is the
    // MoundTool, lower the DigTool, plateau the BrushTool (pulls the ground towards a height), smooth the
    // FeatherTool, ramp the RampTool.
    enum class HeightTool {
        raise,
        lower,
        plateau,
        smooth,
        ramp,
    };
}
