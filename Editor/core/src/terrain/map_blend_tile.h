#pragma once

#include <cstdint>

namespace end_editor {

    // How a blend tile lays a second texture over a cell (the engine's TBlendTileInfo, TileData.h). The
    // flags are the file's bytes (UnsignedByte in the engine), kept as they are.
    struct MapBlendTile {
        std::int32_t tile = 0;  // blendNdx: the tile index laid over (same encoding as MapTerrain::tileIndexes)
        std::uint8_t horizontal = 0;  // horiz
        std::uint8_t vertical = 0;  // vert
        std::uint8_t rightDiagonal = 0;
        std::uint8_t leftDiagonal = 0;
        std::uint8_t inverted = 0;  // bit 0 INVERTED_MASK, bit 1 FLIPPED_MASK (forced flip of 3-way blends)
        std::uint8_t longDiagonal = 0;  // version 3
        // customBlendEdgeClass (version 4): >= 0 drawn with that edge texture class, -1 an alpha ramp.
        std::int32_t customEdgeClass = -1;

        bool operator==(const MapBlendTile&) const = default;
    };
}
