#pragma once

#include "terrain/map_texture_class.h"
#include "textures/texture_atlas_placement.h"

#include <vector>

namespace end_editor {

    // Whether a map's texture classes fit the engine's terrain texture: WorldHeightMap's
    // updateTileTexturePositions, which places the widest classes first on a grid of atlasTilesPerRow
    // slots per side, each class in the first free square found row by row (only the first free slot of
    // a row is tried), and gives a class that finds none no place (WorldBuilder then refuses it).
    class TextureAtlasFit {
      public:
        bool fits(const std::vector<MapTextureClass>& textureClasses) const;

        // The packing itself: whether all fit and the slots the placed classes take.
        TextureAtlasPlacement place(const std::vector<MapTextureClass>& textureClasses) const;
    };
}
