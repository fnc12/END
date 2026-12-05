#pragma once

#include "terrain/map_terrain.h"
#include "textures/global_texture_class.h"
#include "textures/texture_fill_result.h"
#include "textures/texture_limit.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace end_editor {

    // WorldBuilder's floodFill (WorldHeightMapEdit.cpp; FloodFillTool): the region of the cell's base
    // texture class, its cells connected by a side, takes the new class; each keeps its blend (so the
    // region's edges stay blended) and loses its extra blend and cliff stretching, and the blends of the
    // old class on the cells around it become blends of the new one. `replace` does it to every cell of
    // the old class on the map (WorldBuilder's Shift, and what it asks for when the class would not fit);
    // replacing with a class the map lacks and that has no more tiles than the old one swaps the class
    // itself, then optimizes.
    class TextureFiller {
      public:
        // What it did; `textureLimit` says which limit when the class cannot be added.
        TextureFillResult fill(MapTerrain& terrain,
                               std::int32_t x,
                               std::int32_t y,
                               const GlobalTextureClass& globalTextureClass,
                               bool replace,
                               bool use3WayTerrainBlends,
                               const std::vector<GlobalTextureClass>& globalTextureClasses,
                               std::optional<TextureLimit>& textureLimit) const;
    };
}
