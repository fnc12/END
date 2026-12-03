#include "terrain/terrain_block_copier.h"

#include "terrain/cliff_rule.h"

#include <algorithm>

namespace end_editor {

    namespace {
        // The block's columns and rows, clipped to the map.
        struct BlockSpan {
            std::int32_t x0 = 0;
            std::int32_t y0 = 0;
            std::int32_t x1 = 0;
            std::int32_t y1 = 0;
        };

        BlockSpan spanOf(const MapTerrain& terrain, const TerrainBlock& terrainBlock) {
            const auto size = TerrainBlockCopier::blockSize;
            BlockSpan blockSpan;
            blockSpan.x0 = terrainBlock.blockX * size;
            blockSpan.y0 = terrainBlock.blockY * size;
            blockSpan.x1 = std::min(blockSpan.x0 + size, terrain.width);
            blockSpan.y1 = std::min(blockSpan.y0 + size, terrain.height);
            return blockSpan;
        }

        // Copies the block's part of one per-cell array out of (or back into) the terrain.
        template<class Value>
        void copyOut(const std::vector<Value>& values,
                     std::int32_t width,
                     const BlockSpan& blockSpan,
                     std::vector<Value>& out) {
            out.clear();
            if (values.empty()) {
                return;
            }
            out.reserve(std::size_t((blockSpan.x1 - blockSpan.x0) * (blockSpan.y1 - blockSpan.y0)));
            for (std::int32_t y = blockSpan.y0; y < blockSpan.y1; ++y) {
                const auto row = values.begin() + std::ptrdiff_t(y) * width;
                out.insert(out.end(), row + blockSpan.x0, row + blockSpan.x1);
            }
        }

        template<class Value>
        void copyIn(const std::vector<Value>& block,
                    std::int32_t width,
                    const BlockSpan& blockSpan,
                    std::vector<Value>& values) {
            if (block.empty() || values.empty()) {
                return;
            }
            const auto columns = std::size_t(blockSpan.x1 - blockSpan.x0);
            for (std::int32_t y = blockSpan.y0; y < blockSpan.y1; ++y) {
                const auto from = block.begin() + std::ptrdiff_t(std::size_t(y - blockSpan.y0) * columns);
                std::copy_n(from, columns, values.begin() + std::ptrdiff_t(y) * width + blockSpan.x0);
            }
        }
    }

    std::vector<TerrainBlock> TerrainBlockCopier::blocksCovering(const MapTerrain& terrain,
                                                                 const TerrainRectangle& terrainRectangle) const {
        std::vector<TerrainBlock> terrainBlocks;
        const auto x0 = std::max(terrainRectangle.x0, 0);
        const auto y0 = std::max(terrainRectangle.y0, 0);
        const auto x1 = std::min(terrainRectangle.x1, terrain.width);
        const auto y1 = std::min(terrainRectangle.y1, terrain.height);
        if (x0 >= x1 || y0 >= y1) {
            return terrainBlocks;
        }
        for (auto blockY = y0 / blockSize; blockY <= (y1 - 1) / blockSize; ++blockY) {
            for (auto blockX = x0 / blockSize; blockX <= (x1 - 1) / blockSize; ++blockX) {
                TerrainBlock terrainBlock;
                terrainBlock.blockX = blockX;
                terrainBlock.blockY = blockY;
                terrainBlocks.push_back(std::move(terrainBlock));
            }
        }
        return terrainBlocks;
    }

    void TerrainBlockCopier::copy(const MapTerrain& terrain, TerrainBlock& terrainBlock) const {
        const auto blockSpan = spanOf(terrain, terrainBlock);
        copyOut(terrain.heights, terrain.width, blockSpan, terrainBlock.heights);
        copyOut(terrain.tileIndexes, terrain.width, blockSpan, terrainBlock.tileIndexes);
        copyOut(terrain.blendTileIndexes, terrain.width, blockSpan, terrainBlock.blendTileIndexes);
        copyOut(terrain.extraBlendTileIndexes, terrain.width, blockSpan, terrainBlock.extraBlendTileIndexes);
        copyOut(terrain.cliffInfoIndexes, terrain.width, blockSpan, terrainBlock.cliffInfoIndexes);
        // The bits: the block's bytes of each row (blockSize is a multiple of 8).
        const auto rowBytes = CliffRule().rowBytes(terrain);
        const BlockSpan byteSpan{blockSpan.x0 / 8, blockSpan.y0, (blockSpan.x1 + 7) / 8, blockSpan.y1};
        copyOut(terrain.cellCliffState, rowBytes, byteSpan, terrainBlock.cellCliffState);
    }

    void TerrainBlockCopier::restore(MapTerrain& terrain, const TerrainBlock& terrainBlock) const {
        const auto blockSpan = spanOf(terrain, terrainBlock);
        copyIn(terrainBlock.heights, terrain.width, blockSpan, terrain.heights);
        copyIn(terrainBlock.tileIndexes, terrain.width, blockSpan, terrain.tileIndexes);
        copyIn(terrainBlock.blendTileIndexes, terrain.width, blockSpan, terrain.blendTileIndexes);
        copyIn(terrainBlock.extraBlendTileIndexes, terrain.width, blockSpan, terrain.extraBlendTileIndexes);
        copyIn(terrainBlock.cliffInfoIndexes, terrain.width, blockSpan, terrain.cliffInfoIndexes);
        const auto rowBytes = CliffRule().rowBytes(terrain);
        const BlockSpan byteSpan{blockSpan.x0 / 8, blockSpan.y0, (blockSpan.x1 + 7) / 8, blockSpan.y1};
        copyIn(terrainBlock.cellCliffState, rowBytes, byteSpan, terrain.cellCliffState);
    }

    TerrainTables TerrainBlockCopier::copyTables(const MapTerrain& terrain) const {
        return TerrainTables{terrain.bitmapTileCount,
                             terrain.edgeTileCount,
                             terrain.textureClasses,
                             terrain.edgeTextureClasses,
                             terrain.blendTiles,
                             terrain.cliffInfos,
                             terrain.repairedIndexes};
    }

    void TerrainBlockCopier::restoreTables(MapTerrain& terrain, const TerrainTables& terrainTables) const {
        terrain.bitmapTileCount = terrainTables.bitmapTileCount;
        terrain.edgeTileCount = terrainTables.edgeTileCount;
        terrain.textureClasses = terrainTables.textureClasses;
        terrain.edgeTextureClasses = terrainTables.edgeTextureClasses;
        terrain.blendTiles = terrainTables.blendTiles;
        terrain.cliffInfos = terrainTables.cliffInfos;
        terrain.repairedIndexes = terrainTables.repairedIndexes;
    }
}
