#pragma once

#include "terrain/terrain_shape.h"

#include <string>

namespace end_editor {

    // "terrain.paint\t<shape>\t<class>[\t<auto|none>]": every cell whose middle is in the shape shows the
    // class (WorldBuilder's setTileNdx), then with `auto` (the default) the edges are blended outward
    // (autoBlendOut from the painted cells). One undo step.
    struct PaintTexture {
        TerrainShape terrainShape;
        std::string texture;
        bool autoBlend = true;

        bool operator==(const PaintTexture&) const = default;
    };
}
