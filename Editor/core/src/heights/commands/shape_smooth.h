#pragma once

#include "terrain/terrain_shape.h"

#include <cstdint>

namespace end_editor {

    // "terrain.smooth\t<shape>\t<strength>[\t<radius>]": the ground inside a shape pulled towards the
    // average around each sample, `strength` 0..1 of the way (FeatherTool's rate / 255), the average over
    // `radius` samples on each side (1..5, WorldBuilder's default 1). One undo step.
    struct ShapeSmooth {
        TerrainShape terrainShape;
        float strength = 0;
        std::int32_t radius = 1;

        bool operator==(const ShapeSmooth&) const = default;
    };
}
