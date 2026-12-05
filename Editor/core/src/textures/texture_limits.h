#pragma once

#include <cstdint>

namespace end_editor {

    // The engine's limits of BlendTileData (WorldHeightMap.h; TileData.h and TerrainTex.h of this fork).
    inline constexpr std::int32_t numSourceTiles = 1024;  // NUM_SOURCE_TILES
    inline constexpr std::int32_t numTextureClasses = 256;  // NUM_TEXTURE_CLASSES
    inline constexpr std::int32_t numBlendTiles = 16192;  // NUM_BLEND_TILES
    inline constexpr std::int32_t numCliffInfo = 32384;  // NUM_CLIFF_INFO
    // The engine's terrain texture: TEXTURE_WIDTH pixels per side in this fork (WorldHeightMap.cpp).
    inline constexpr std::int32_t atlasTextureWidth = 8192;
    // One slot of the atlas: a tile with its padding, TILE_PIXEL_EXTENT + TILE_OFFSET pixels per side
    // (TileData.h, TerrainTex.h).
    inline constexpr std::int32_t atlasSlotPixels = 256 + 8;
    // updateTileTexturePositions' grid: TEXTURE_WIDTH / (TILE_PIXEL_EXTENT + TILE_OFFSET) slots of a tile
    // per side, 8192 / (256 + 8) in this fork.
    inline constexpr std::int32_t atlasTilesPerRow = atlasTextureWidth / atlasSlotPixels;
    // TBlendTileInfo::inverted's bits (TileData.h).
    inline constexpr std::uint8_t invertedMask = 0x1;  // INVERTED_MASK
    inline constexpr std::uint8_t flippedMask = 0x2;  // FLIPPED_MASK
}
