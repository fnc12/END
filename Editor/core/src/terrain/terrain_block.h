#pragma once

#include <cstdint>
#include <vector>

namespace end_editor {

    // A copy of one block of a MapTerrain's per-sample and per-cell data (TerrainBlockCopier): the
    // block (blockX, blockY) holds samples and cells blockX * 32 .. + 31 by blockY * 32 .. + 31 (fewer
    // at the map's north and east edges), row by row; cellCliffState holds the bytes of the block's
    // columns of each row (4 bytes, a block starts on a byte).
    struct TerrainBlock {
        std::int32_t blockX = 0;
        std::int32_t blockY = 0;
        std::vector<std::uint8_t> heights;
        std::vector<std::int16_t> tileIndexes;
        std::vector<std::int16_t> blendTileIndexes;
        std::vector<std::int16_t> extraBlendTileIndexes;
        std::vector<std::int16_t> cliffInfoIndexes;
        std::vector<std::uint8_t> cellCliffState;

        bool operator==(const TerrainBlock&) const = default;
    };
}
