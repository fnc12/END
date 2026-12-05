#pragma once

#include "passability/passability_mode.h"
#include "terrain/terrain_shape.h"

namespace end_editor {

    // "terrain.passability\t<shape>\t<auto|passable|impassable>": every cell whose middle is in the shape gets
    // the mode (auto: the engine's rule from the heights of its corners). One undo step.
    struct PaintPassability {
        TerrainShape terrainShape;
        PassabilityMode passabilityMode = PassabilityMode::impassable;

        bool operator==(const PaintPassability&) const = default;
    };
}
