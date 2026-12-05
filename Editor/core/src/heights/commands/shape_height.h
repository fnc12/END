#pragma once

#include "heights/height_mode.h"
#include "terrain/terrain_shape.h"

namespace end_editor {

    // "terrain.height\t<shape>\t<set|raise|lower|at_least|at_most>\t<value>[\t<feather>]": the ground of a
    // shape set to, raised or lowered by `value` world units (rounded to a step), softened over `feather`
    // world units around it. One undo step.
    struct ShapeHeight {
        TerrainShape terrainShape;
        HeightMode heightMode = HeightMode::set;
        float value = 0;
        float feather = 0;

        bool operator==(const ShapeHeight&) const = default;
    };
}
