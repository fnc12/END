#pragma once

#include "heights/ramp_end.h"

namespace end_editor {

    // "terrain.ramp\t<x0>,<y0>[,<z0>]\t<x1>,<y1>[,<z1>]\t<width>": WorldBuilder's ramp between two points
    // (world units), `width` across; an end without a height starts or ends at the ground there. One undo
    // step.
    struct RampTerrain {
        RampEnd startRampEnd;
        RampEnd endRampEnd;
        float width = 40;

        bool operator==(const RampTerrain&) const = default;
    };
}
