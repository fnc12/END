#include "agent/readers/store_terrain_reader.h"

#include "map_file.h"
#include "terrain/cliff_rule.h"
#include "water/water_locator.h"

#include <algorithm>
#include <array>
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
        const auto waterAreas = this->waterAreas();
        const WaterLocator waterLocator;
        if (const auto* water = waterLocator.waterAt(waterAreas, float(x), float(y))) {
            const auto height = waterLocator.waterHeight(*water);
            terrainPoint.terrainWater =
                TerrainWater{water->id, water->name, water->river, height, terrainPoint.groundHeight < height};
        }
        return terrainPoint;
    }

    std::vector<MapPolygon> StoreTerrainReader::waterAreas() const {
        using namespace sqlite_orm;
        std::vector<MapPolygon> waterAreas;
        for (auto& polygonRow: this->storage.iterate<MapPolygonRow>(where(c(&MapPolygonRow::water) == true),
                                                                    order_by(&MapPolygonRow::position))) {
            MapPolygon mapPolygon;
            mapPolygon.id = std::int32_t(polygonRow.triggerId);
            mapPolygon.name = std::move(polygonRow.name);
            mapPolygon.layer = std::move(polygonRow.layer);
            mapPolygon.water = true;
            mapPolygon.river = polygonRow.river;
            mapPolygon.riverStart = polygonRow.riverStart;
            mapPolygon.points.reserve(std::size_t(polygonRow.pointCount));
            for (const auto& pointRow: this->storage.iterate<MapPolygonPointRow>(
                     where(c(&MapPolygonPointRow::triggerId) == polygonRow.triggerId),
                     order_by(&MapPolygonPointRow::position))) {
                mapPolygon.points.push_back({pointRow.x, pointRow.y, pointRow.z});
            }
            waterAreas.push_back(std::move(mapPolygon));
        }
        return waterAreas;
    }

    std::optional<MapSnapshot> StoreTerrainReader::mapSnapshot(const std::vector<SnapshotLayer>& snapshotLayers) const {
        using namespace sqlite_orm;
        auto mapRows = this->storage.select(columns(&MapRow::name,
                                                    &MapRow::width,
                                                    &MapRow::height,
                                                    &MapRow::border,
                                                    &MapRow::playableX0,
                                                    &MapRow::playableY0,
                                                    &MapRow::playableX1,
                                                    &MapRow::playableY1,
                                                    &MapRow::heights,
                                                    &MapRow::state),
                                            where(c(&MapRow::id) == 1),
                                            limit(1));
        if (mapRows.empty()) {
            return std::nullopt;
        }
        auto& [name, width, height, border, playableX0, playableY0, playableX1, playableY1, heights, state] =
            mapRows.front();
        if (state != "ready" || heights.empty()) {
            return std::nullopt;
        }
        MapSnapshot mapSnapshot;
        auto& snapshotInfo = mapSnapshot.snapshotInfo;
        snapshotInfo.name = std::move(name);
        snapshotInfo.width = width;
        snapshotInfo.height = height;
        snapshotInfo.border = border;
        snapshotInfo.playableX0 = playableX0;
        snapshotInfo.playableY0 = playableY0;
        snapshotInfo.playableX1 = playableX1;
        snapshotInfo.playableY1 = playableY1;
        const auto [lowest, highest] = std::minmax_element(heights.begin(), heights.end(), [](char left, char right) {
            return std::uint8_t(left) < std::uint8_t(right);
        });
        snapshotInfo.lowestHeight = double(std::uint8_t(*lowest)) * mapHeightScale;
        snapshotInfo.highestHeight = double(std::uint8_t(*highest)) * mapHeightScale;
        if (std::find(snapshotLayers.begin(), snapshotLayers.end(), SnapshotLayer::water) == snapshotLayers.end()) {
            return mapSnapshot;
        }
        const auto waterAreas = this->waterAreas();
        std::vector<SnapshotWaterArea> snapshotWaterAreas;
        snapshotWaterAreas.reserve(waterAreas.size());
        for (const auto& waterArea: waterAreas) {
            SnapshotWaterArea snapshotWaterArea;
            snapshotWaterArea.id = waterArea.id;
            snapshotWaterArea.name = waterArea.name;
            snapshotWaterArea.river = waterArea.river;
            snapshotWaterArea.height = waterArea.points.empty() ? 0 : double(waterArea.points.front().at(2));
            for (const auto& point: waterArea.points) {
                snapshotWaterArea.points.push_back({point.at(0), point.at(1), point.at(2)});
            }
            snapshotWaterAreas.push_back(std::move(snapshotWaterArea));
        }
        // The pathfinder's classification of the playable cells (Pathfinder::classifyMapCell): a cell is
        // water when any of its four corners is under water. Each sample of the playable area once: the
        // water area there (an index into waterAreas, -1 none) when the ground is below it.
        const auto cellsX = std::max(0, int(std::floor(playableX1 / mapXYFactor)));
        const auto cellsY = std::max(0, int(std::floor(playableY1 / mapXYFactor)));
        const WaterLocator waterLocator;
        std::vector<int> wetSamples(std::size_t(cellsX + 1) * std::size_t(cellsY + 1), -1);
        for (int j = 0; j <= cellsY && !waterAreas.empty(); ++j) {
            for (int i = 0; i <= cellsX; ++i) {
                const auto sampleX = std::min(i + border, width - 1);
                const auto sampleY = std::min(j + border, height - 1);
                const auto ground =
                    float(std::uint8_t(heights.at(std::size_t(sampleY * width + sampleX)))) * mapHeightScale;
                const auto* water = waterLocator.waterAt(waterAreas, float(i) * mapXYFactor, float(j) * mapXYFactor);
                if (water && ground < waterLocator.waterHeight(*water)) {
                    wetSamples.at(std::size_t(j * (cellsX + 1) + i)) = int(water - waterAreas.data());
                }
            }
        }
        std::vector<int> touched;
        for (int j = 0; j < cellsY && !waterAreas.empty(); ++j) {
            for (int i = 0; i < cellsX; ++i) {
                touched.clear();
                for (const auto [cornerX, cornerY]: {std::array<int, 2>{i, j},
                                                     std::array<int, 2>{i, j + 1},
                                                     std::array<int, 2>{i + 1, j + 1},
                                                     std::array<int, 2>{i + 1, j}}) {
                    const auto area = wetSamples.at(std::size_t(cornerY * (cellsX + 1) + cornerX));
                    if (area >= 0 && std::find(touched.begin(), touched.end(), area) == touched.end()) {
                        touched.push_back(area);
                    }
                }
                if (!touched.empty()) {
                    ++mapSnapshot.cellsUnderWater;
                }
                for (const auto area: touched) {
                    ++snapshotWaterAreas.at(std::size_t(area)).cellsUnderWater;
                }
            }
        }
        mapSnapshot.water = std::move(snapshotWaterAreas);
        return mapSnapshot;
    }
}
