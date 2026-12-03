#include "agent/readers/store_terrain_reader.h"

#include "map_file.h"
#include "terrain/cliff_rule.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace end_editor::agent {

    namespace {
        // The store's int16 blob at one cell, 0 outside it.
        int cellValue(const std::vector<char>& blob, std::size_t cell) {
            if ((cell + 1) * 2 > blob.size()) {
                return 0;
            }
            std::int16_t value = 0;
            std::memcpy(&value, blob.data() + cell * 2, 2);
            return value;
        }
    }

    StoreTerrainReader::StoreTerrainReader(Storage& storage) : storage(storage) {}

    std::optional<TerrainSummary> StoreTerrainReader::terrainSummary() const {
        using namespace sqlite_orm;
        const auto dataRows = this->storage.select(columns(&MapTerrainDataRow::heightMapVersion,
                                                           &MapTerrainDataRow::blendTileVersion,
                                                           &MapTerrainDataRow::bitmapTileCount,
                                                           &MapTerrainDataRow::blendTileCount,
                                                           &MapTerrainDataRow::cliffInfoCount,
                                                           &MapTerrainDataRow::edgeTileCount,
                                                           &MapTerrainDataRow::repairedIndices,
                                                           &MapTerrainDataRow::storedCliffCells,
                                                           &MapTerrainDataRow::ruleCliffCells,
                                                           &MapTerrainDataRow::paintedCells),
                                                   where(c(&MapTerrainDataRow::id) == 1),
                                                   limit(1));
        auto mapRows = this->storage.select(columns(&MapRow::width, &MapRow::height, &MapRow::border, &MapRow::heights),
                                            where(c(&MapRow::id) == 1),
                                            limit(1));
        if (dataRows.empty() || mapRows.empty()) {
            return std::nullopt;
        }
        const auto& [heightMapVersion,
                     blendTileVersion,
                     bitmapTileCount,
                     blendTileCount,
                     cliffInfoCount,
                     edgeTileCount,
                     repairedIndices,
                     storedCliffCells,
                     ruleCliffCells,
                     paintedCells] = dataRows.front();
        const auto& [width, height, border, heights] = mapRows.front();
        TerrainSummary terrainSummary;
        terrainSummary.heightMapVersion = heightMapVersion;
        terrainSummary.blendTileVersion = blendTileVersion;
        terrainSummary.width = width;
        terrainSummary.height = height;
        terrainSummary.border = border;
        if (!heights.empty()) {
            const auto [lowest, highest] =
                std::minmax_element(heights.begin(), heights.end(), [](char left, char right) {
                    return std::uint8_t(left) < std::uint8_t(right);
                });
            terrainSummary.lowestHeight = double(std::uint8_t(*lowest)) * mapHeightScale;
            terrainSummary.highestHeight = double(std::uint8_t(*highest)) * mapHeightScale;
        }
        terrainSummary.bitmapTileCount = bitmapTileCount;
        terrainSummary.blendTileCount = blendTileCount;
        terrainSummary.cliffInfoCount = cliffInfoCount;
        terrainSummary.edgeTileCount = edgeTileCount;
        terrainSummary.repairedIndices = repairedIndices;
        terrainSummary.terrainPassability = TerrainPassability{storedCliffCells, ruleCliffCells, paintedCells};
        for (auto& boundaryRow:
             this->storage.iterate<MapTerrainBoundaryRow>(order_by(&MapTerrainBoundaryRow::position))) {
            terrainSummary.boundaries.push_back(TerrainBoundary{boundaryRow.x, boundaryRow.y});
        }
        for (auto& classRow: this->storage.iterate<MapTerrainClassRow>(
                 multi_order_by(order_by(&MapTerrainClassRow::edge), order_by(&MapTerrainClassRow::position)))) {
            auto& textureClasses = classRow.edge ? terrainSummary.edgeTextureClasses : terrainSummary.textureClasses;
            textureClasses.push_back(TerrainTextureClass{std::move(classRow.name),
                                                         classRow.firstTile,
                                                         classRow.numTiles,
                                                         classRow.width,
                                                         classRow.cells});
        }
        return terrainSummary;
    }

    std::optional<TerrainPoint> StoreTerrainReader::terrainPoint(double x, double y) const {
        using namespace sqlite_orm;
        auto mapRows = this->storage.select(columns(&MapRow::width, &MapRow::height, &MapRow::border, &MapRow::heights),
                                            where(c(&MapRow::id) == 1),
                                            limit(1));
        auto dataRows = this->storage.get_all<MapTerrainDataRow>(where(c(&MapTerrainDataRow::id) == 1), limit(1));
        if (mapRows.empty() || dataRows.empty()) {
            return std::nullopt;
        }
        auto& [width, height, border, heights] = mapRows.front();
        const auto& dataRow = dataRows.front();
        // The cell under the point; the cells are between the samples (width - 1 by height - 1).
        const auto cellX = std::int64_t(std::floor(x / mapXYFactor)) + border;
        const auto cellY = std::int64_t(std::floor(y / mapXYFactor)) + border;
        if (!std::isfinite(x) || !std::isfinite(y) || cellX < 0 || cellY < 0 || cellX >= width - 1 ||
            cellY >= height - 1) {
            return std::nullopt;
        }
        MapTerrain terrain;
        terrain.width = width;
        terrain.height = height;
        terrain.border = border;
        terrain.heights.assign(heights.begin(), heights.end());
        terrain.cellCliffState.assign(dataRow.cellCliffState.begin(), dataRow.cellCliffState.end());
        const CliffRule cliffRule;
        const auto cell = std::size_t(cellY * width + cellX);
        TerrainPoint terrainPoint;
        terrainPoint.x = x;
        terrainPoint.y = y;
        terrainPoint.cellX = int(cellX);
        terrainPoint.cellY = int(cellY);
        terrainPoint.groundHeight = groundHeight(terrain, float(x), float(y));
        terrainPoint.tileIndex = cellValue(dataRow.tileIndexes, cell);
        terrainPoint.blendTileIndex = cellValue(dataRow.blendTileIndexes, cell);
        terrainPoint.extraBlendTileIndex = cellValue(dataRow.extraBlendTileIndexes, cell);
        terrainPoint.cliffInfoIndex = cellValue(dataRow.cliffInfoIndexes, cell);
        terrainPoint.cliff = cliffRule.cliffState(terrain, terrainPoint.cellX, terrainPoint.cellY);
        terrainPoint.cliffFromHeights = cliffRule.isCliffFromHeights(terrain, terrainPoint.cellX, terrainPoint.cellY);
        const auto tile = terrainPoint.tileIndex >> 2;
        const auto classRows = this->storage.select(
            &MapTerrainClassRow::name,
            where(c(&MapTerrainClassRow::edge) == false and c(&MapTerrainClassRow::firstTile) >= 0 and
                  c(&MapTerrainClassRow::firstTile) <= tile and
                  c(&MapTerrainClassRow::firstTile) + c(&MapTerrainClassRow::numTiles) > tile),
            order_by(&MapTerrainClassRow::position),
            limit(1));
        if (!classRows.empty() && dataRow.blendTileVersion != 0) {
            terrainPoint.textureClass = classRows.front();
        }
        const auto boundaryRows =
            this->storage.get_all<MapTerrainBoundaryRow>(where(c(&MapTerrainBoundaryRow::position) == 0), limit(1));
        if (!boundaryRows.empty()) {
            const auto& boundaryRow = boundaryRows.front();
            terrainPoint.playable = x >= 0 && y >= 0 && x <= double(boundaryRow.x) * mapXYFactor &&
                                    y <= double(boundaryRow.y) * mapXYFactor;
        }
        return terrainPoint;
    }
}
