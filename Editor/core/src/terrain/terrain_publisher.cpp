#include "terrain/terrain_publisher.h"

#include "terrain/cliff_rule.h"

#include <cstring>

namespace end_editor {

    namespace {
        template<class Value>
        std::vector<char> blobOf(const std::vector<Value>& values) {
            std::vector<char> blob(values.size() * sizeof(Value));
            if (!blob.empty()) {
                std::memcpy(blob.data(), values.data(), blob.size());
            }
            return blob;
        }
    }

    void TerrainPublisher::publish(Storage& storage, const MapTerrain& terrain) const {
        this->clear(storage);
        const CliffRule cliffRule;
        MapTerrainDataRow mapTerrainDataRow;
        mapTerrainDataRow.heightMapVersion = terrain.heightMapVersion;
        mapTerrainDataRow.blendTileVersion = terrain.blendTileVersion;
        mapTerrainDataRow.bitmapTileCount = terrain.bitmapTileCount;
        mapTerrainDataRow.blendTileCount = int(terrain.blendTiles.size());
        mapTerrainDataRow.cliffInfoCount = int(terrain.cliffInfos.size());
        mapTerrainDataRow.edgeTileCount = terrain.edgeTileCount;
        mapTerrainDataRow.repairedIndices = int(terrain.repairedIndexes.size());
        // The cells are those between samples: width - 1 by height - 1 (initCliffFlagsFromHeights).
        for (std::int32_t y = 0; y + 1 < terrain.height; ++y) {
            for (std::int32_t x = 0; x + 1 < terrain.width; ++x) {
                const bool stored = cliffRule.cliffState(terrain, x, y);
                const bool rule = cliffRule.isCliffFromHeights(terrain, x, y);
                mapTerrainDataRow.storedCliffCells += stored;
                mapTerrainDataRow.ruleCliffCells += rule;
                mapTerrainDataRow.paintedCells += stored != rule;
            }
        }
        mapTerrainDataRow.tileIndexes = blobOf(terrain.tileIndexes);
        mapTerrainDataRow.blendTileIndexes = blobOf(terrain.blendTileIndexes);
        mapTerrainDataRow.extraBlendTileIndexes = blobOf(terrain.extraBlendTileIndexes);
        mapTerrainDataRow.cliffInfoIndexes = blobOf(terrain.cliffInfoIndexes);
        mapTerrainDataRow.cellCliffState = blobOf(terrain.cellCliffState);
        std::vector<std::int32_t> blendTileTiles;
        blendTileTiles.reserve(terrain.blendTiles.size());
        for (const auto& mapBlendTile: terrain.blendTiles) {
            blendTileTiles.push_back(mapBlendTile.tile);
        }
        mapTerrainDataRow.blendTileTiles = blobOf(blendTileTiles);
        std::vector<std::int32_t> cliffInfoTiles;
        cliffInfoTiles.reserve(terrain.cliffInfos.size());
        for (const auto& mapCliffInfo: terrain.cliffInfos) {
            cliffInfoTiles.push_back(mapCliffInfo.tile);
        }
        mapTerrainDataRow.cliffInfoTiles = blobOf(cliffInfoTiles);
        storage.replace(mapTerrainDataRow);

        // Cells per texture class: the class whose tiles hold the cell's base tile
        // (getTextureClassFromNdx).
        std::vector<int> cells(terrain.textureClasses.size(), 0);
        for (const auto tileIndex: terrain.tileIndexes) {
            const auto tile = tileIndex >> 2;
            for (std::size_t position = 0; position < terrain.textureClasses.size(); ++position) {
                const auto& textureClass = terrain.textureClasses.at(position);
                if (textureClass.firstTile >= 0 && tile >= textureClass.firstTile &&
                    tile < textureClass.firstTile + textureClass.numTiles) {
                    ++cells.at(position);
                    break;
                }
            }
        }
        const auto insertClasses = [&](const std::vector<MapTextureClass>& textureClasses, bool edge) {
            for (std::size_t position = 0; position < textureClasses.size(); ++position) {
                const auto& textureClass = textureClasses.at(position);
                storage.insert(MapTerrainClassRow{0,
                                                  int(position),
                                                  edge,
                                                  textureClass.name,
                                                  textureClass.firstTile,
                                                  textureClass.numTiles,
                                                  textureClass.width,
                                                  edge ? 0 : cells.at(position)});
            }
        };
        insertClasses(terrain.textureClasses, false);
        insertClasses(terrain.edgeTextureClasses, true);
        for (std::size_t position = 0; position < terrain.boundaries.size(); ++position) {
            const auto& terrainBoundary = terrain.boundaries.at(position);
            storage.insert(MapTerrainBoundaryRow{0, int(position), terrainBoundary.x, terrainBoundary.y});
        }
    }

    void TerrainPublisher::clear(Storage& storage) const {
        storage.remove_all<MapTerrainDataRow>();
        storage.remove_all<MapTerrainClassRow>();
        storage.remove_all<MapTerrainBoundaryRow>();
    }
}
