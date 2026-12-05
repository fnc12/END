#pragma once

#include <cstdint>

namespace end_editor {

    // How much of the engine's limits a map's BlendTileData takes (TextureUsageMeter): the tiles of all its
    // texture classes (NUM_SOURCE_TILES), the classes (NUM_TEXTURE_CLASSES), the terrain texture's area the
    // packing of updateTileTexturePositions gives the classes (pixels, a tile with its padding per slot) and
    // whether every class found a place, and the blend tile records with the unused slot 0
    // (NUM_BLEND_TILES, findOrCreateBlendTile's count).
    struct TextureUsage {
        std::int32_t sourceTiles = 0;
        std::int32_t textureClasses = 0;
        std::int32_t atlasSlots = 0;
        std::int64_t atlasArea = 0;
        bool atlasFits = true;
        std::int32_t blendTiles = 0;

        bool operator==(const TextureUsage&) const = default;
    };
}
