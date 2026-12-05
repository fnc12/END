#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // A texture class the map can be painted with: a Terrain.ini TerrainType whose TGA the game has, as
    // WorldBuilder loads it (WorldHeightMapEdit::loadImagesFromTerrainType, its TGlobalTextureClass): the
    // largest square of at most 10 x 10 tiles of 64 x 64 pixels the image holds (countTiles).
    struct GlobalTextureClass {
        std::string name;  // the TerrainType's name, as Terrain.ini writes it
        std::int32_t numTiles = 0;  // width * width
        std::int32_t width = 0;  // tiles per side, 1..10
        bool blendEdge = false;  // BlendEdges: a custom blend edge, never tiled (getTileNdxForClass)

        bool operator==(const GlobalTextureClass&) const = default;
    };
}
