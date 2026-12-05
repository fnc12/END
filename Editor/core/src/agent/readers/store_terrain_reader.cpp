#include "agent/readers/store_terrain_reader.h"

#include "map_file.h"
#include "terrain/cliff_rule.h"
#include "water/water_locator.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string_view>

namespace end_editor::agent {

    namespace {
        // The store's int32 blob at one index, 0 outside it.
        int recordValue(const std::vector<char>& blob, std::size_t index) {
            if ((index + 1) * 4 > blob.size()) {
                return 0;
            }
            std::int32_t value = 0;
            std::memcpy(&value, blob.data() + index * 4, 4);
            return value;
        }

        // The keys of the "textures" layer, in the order of the map's texture classes.
        constexpr std::string_view textureKeys = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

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

    std::string StoreTerrainReader::textureClassOf(const std::vector<MapTerrainClassRow>& classRows,
                                                   int tileIndex) const {
        const auto tile = tileIndex >> 2;
        for (const auto& classRow: classRows) {
            if (classRow.firstTile >= 0 && tile >= classRow.firstTile &&
                tile < classRow.firstTile + classRow.numTiles) {
                return classRow.name;
            }
        }
        return "";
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
        if (dataRow.blendTileVersion != 0) {
            const auto classRows =
                this->storage.get_all<MapTerrainClassRow>(where(c(&MapTerrainClassRow::edge) == false),
                                                          order_by(&MapTerrainClassRow::position));
            terrainPoint.textureClass = this->textureClassOf(classRows, terrainPoint.tileIndex);
            if (terrainPoint.blendTileIndex > 0) {
                terrainPoint.blendTextureClass =
                    this->textureClassOf(classRows,
                                         recordValue(dataRow.blendTileTiles, std::size_t(terrainPoint.blendTileIndex)));
            }
            if (terrainPoint.cliffInfoIndex > 0) {
                terrainPoint.cliffTextureClass =
                    this->textureClassOf(classRows,
                                         recordValue(dataRow.cliffInfoTiles, std::size_t(terrainPoint.cliffInfoIndex)));
            }
            if (terrainPoint.extraBlendTileIndex > 0) {
                terrainPoint.extraBlendTextureClass = this->textureClassOf(
                    classRows,
                    recordValue(dataRow.blendTileTiles, std::size_t(terrainPoint.extraBlendTileIndex)));
            }
            const auto restrictions =
                this->storage.select(&TerrainTextureRow::restrictConstruction,
                                     where(c(&TerrainTextureRow::name) == terrainPoint.textureClass),
                                     limit(1));
            terrainPoint.restrictConstruction = !restrictions.empty() && restrictions.front();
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

    std::optional<MapSnapshot> StoreTerrainReader::mapSnapshot(const GetMapSnapshot& getMapSnapshot) const {
        const auto& snapshotLayers = getMapSnapshot.snapshotLayers;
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
        const auto asked = [&](SnapshotLayer snapshotLayer) {
            return std::find(snapshotLayers.begin(), snapshotLayers.end(), snapshotLayer) != snapshotLayers.end();
        };
        if (asked(SnapshotLayer::heights) || asked(SnapshotLayer::passability) || asked(SnapshotLayer::textures)) {
            this->gridLayers(getMapSnapshot, width, height, border, heights, mapSnapshot);
        }
        if (!asked(SnapshotLayer::water)) {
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

    void StoreTerrainReader::gridLayers(const GetMapSnapshot& getMapSnapshot,
                                        int width,
                                        int height,
                                        int border,
                                        const std::vector<char>& heights,
                                        MapSnapshot& mapSnapshot) const {
        using namespace sqlite_orm;
        // The region's cells (border included in the numbering), clipped to the map's cells.
        int cellX0 = border;
        int cellY0 = border;
        int cellX1 = border;
        int cellY1 = border;
        const auto boundaryRows =
            this->storage.get_all<MapTerrainBoundaryRow>(where(c(&MapTerrainBoundaryRow::position) == 0), limit(1));
        if (!boundaryRows.empty()) {
            cellX1 = border + boundaryRows.front().x;
            cellY1 = border + boundaryRows.front().y;
        } else {
            cellX1 = width - 1 - border;
            cellY1 = height - 1 - border;
        }
        if (getMapSnapshot.snapshotRegion) {
            const auto& snapshotRegion = *getMapSnapshot.snapshotRegion;
            cellX0 = int(std::floor(snapshotRegion.x0 / mapXYFactor)) + border;
            cellY0 = int(std::floor(snapshotRegion.y0 / mapXYFactor)) + border;
            cellX1 = int(std::ceil(snapshotRegion.x1 / mapXYFactor)) + border;
            cellY1 = int(std::ceil(snapshotRegion.y1 / mapXYFactor)) + border;
        }
        cellX0 = std::clamp(cellX0, 0, std::max(width - 1, 0));
        cellY0 = std::clamp(cellY0, 0, std::max(height - 1, 0));
        cellX1 = std::clamp(cellX1, cellX0, std::max(width - 1, 0));
        cellY1 = std::clamp(cellY1, cellY0, std::max(height - 1, 0));
        const auto cellsX = cellX1 - cellX0;
        const auto cellsY = cellY1 - cellY0;
        const auto grid = getMapSnapshot.grid.value_or(
            std::max(1, (std::max(cellsX, cellsY) + snapshotDefaultBlocks - 1) / snapshotDefaultBlocks));
        const auto columns = std::max(1, (cellsX + grid - 1) / grid);
        const auto rows = std::max(1, (cellsY + grid - 1) / grid);
        const auto heightAt = [&](int x, int y) {
            return double(std::uint8_t(heights.at(std::size_t(y) * std::size_t(width) + std::size_t(x)))) *
                   mapHeightScale;
        };
        const auto& snapshotLayers = getMapSnapshot.snapshotLayers;
        if (std::find(snapshotLayers.begin(), snapshotLayers.end(), SnapshotLayer::heights) != snapshotLayers.end()) {
            SnapshotHeights snapshotHeights;
            snapshotHeights.grid = grid;
            snapshotHeights.originX = double(cellX0 - border) * mapXYFactor;
            snapshotHeights.originY = double(cellY0 - border) * mapXYFactor;
            snapshotHeights.columns = columns;
            snapshotHeights.rows = rows;
            for (int row = 0; row < rows; ++row) {
                for (int column = 0; column < columns; ++column) {
                    // The samples at the corners of the block's cells.
                    const auto x0 = cellX0 + column * grid;
                    const auto y0 = cellY0 + row * grid;
                    const auto x1 = std::min(x0 + grid, cellX1);
                    const auto y1 = std::min(y0 + grid, cellY1);
                    double lowest = heightAt(x0, y0);
                    double highest = lowest;
                    double total = 0;
                    int samples = 0;
                    for (auto y = y0; y <= y1; ++y) {
                        for (auto x = x0; x <= x1; ++x) {
                            const auto ground = heightAt(x, y);
                            lowest = std::min(lowest, ground);
                            highest = std::max(highest, ground);
                            total += ground;
                            ++samples;
                        }
                    }
                    snapshotHeights.lowest.push_back(lowest);
                    snapshotHeights.mean.push_back(std::round(total / samples * 1000) / 1000);
                    snapshotHeights.highest.push_back(highest);
                }
            }
            mapSnapshot.heights = std::move(snapshotHeights);
        }
        if (std::find(snapshotLayers.begin(), snapshotLayers.end(), SnapshotLayer::textures) != snapshotLayers.end()) {
            // Each block: the texture class most of its cells show as their base texture (the first class of
            // the map's order on a tie).
            const auto classRows =
                this->storage.get_all<MapTerrainClassRow>(where(c(&MapTerrainClassRow::edge) == false),
                                                          order_by(&MapTerrainClassRow::position));
            const auto tileRows = this->storage.select(
                &MapTerrainDataRow::tileIndexes,
                where(c(&MapTerrainDataRow::id) == 1 and c(&MapTerrainDataRow::blendTileVersion) != 0),
                limit(1));
            std::vector<int> tileClasses;  // tile number -> position in classRows, -1 none
            for (std::size_t position = 0; position < classRows.size(); ++position) {
                const auto& classRow = classRows.at(position);
                for (int tile = std::max(classRow.firstTile, 0); tile < classRow.firstTile + classRow.numTiles;
                     ++tile) {
                    if (std::size_t(tile) >= tileClasses.size()) {
                        tileClasses.resize(std::size_t(tile) + 1, -1);
                    }
                    if (tileClasses.at(std::size_t(tile)) < 0) {
                        tileClasses.at(std::size_t(tile)) = int(position);
                    }
                }
            }
            SnapshotTextures snapshotTextures;
            snapshotTextures.grid = grid;
            std::vector<int> classCells(classRows.size(), 0);
            std::vector<int> blockCells(classRows.size() + 1, 0);
            for (int row = 0; row < rows; ++row) {
                std::string marks;
                for (int column = 0; column < columns; ++column) {
                    std::fill(blockCells.begin(), blockCells.end(), 0);
                    const auto x0 = cellX0 + column * grid;
                    const auto y0 = cellY0 + row * grid;
                    for (auto y = y0; y < std::min(y0 + grid, cellY1); ++y) {
                        for (auto x = x0; x < std::min(x0 + grid, cellX1); ++x) {
                            const auto tile =
                                tileRows.empty() ? -1 : cellValue(tileRows.front(), std::size_t(y * width + x)) >> 2;
                            const auto position = tile >= 0 && std::size_t(tile) < tileClasses.size()
                                                      ? tileClasses.at(std::size_t(tile))
                                                      : -1;
                            if (position >= 0) {
                                ++classCells.at(std::size_t(position));
                                ++blockCells.at(std::size_t(position));
                            } else {
                                ++blockCells.back();
                            }
                        }
                    }
                    const auto most = std::max_element(blockCells.begin(), blockCells.end());
                    const auto position = std::size_t(most - blockCells.begin());
                    if (position == classRows.size()) {
                        marks.push_back('?');
                    } else {
                        marks.push_back(position < textureKeys.size() ? textureKeys.at(position) : '*');
                    }
                }
                snapshotTextures.rows.push_back(std::move(marks));
            }
            for (std::size_t position = 0; position < classRows.size(); ++position) {
                if (classCells.at(position) == 0) {
                    continue;
                }
                const auto& name = classRows.at(position).name;
                const auto restrictions = this->storage.select(&TerrainTextureRow::restrictConstruction,
                                                               where(c(&TerrainTextureRow::name) == name),
                                                               limit(1));
                snapshotTextures.legend.push_back(
                    SnapshotTextureKey{position < textureKeys.size() ? std::string(1, textureKeys.at(position)) : "*",
                                       name,
                                       classCells.at(position),
                                       !restrictions.empty() && restrictions.front()});
            }
            mapSnapshot.textures = std::move(snapshotTextures);
        }
        if (std::find(snapshotLayers.begin(), snapshotLayers.end(), SnapshotLayer::passability) ==
            snapshotLayers.end()) {
            return;
        }
        MapTerrain terrain;
        terrain.width = width;
        terrain.height = height;
        terrain.heights.assign(heights.begin(), heights.end());
        const auto dataRows =
            this->storage.select(&MapTerrainDataRow::cellCliffState, where(c(&MapTerrainDataRow::id) == 1), limit(1));
        if (!dataRows.empty()) {
            terrain.cellCliffState.assign(dataRows.front().begin(), dataRows.front().end());
        }
        // Each sample of the region once: under a water area (the pathfinder's classifyMapCell makes a cell
        // water when one of its corners is).
        const auto waterAreas = this->waterAreas();
        const WaterLocator waterLocator;
        std::vector<char> wet(std::size_t(cellsX + 1) * std::size_t(cellsY + 1), 0);
        for (int y = 0; y <= cellsY && !waterAreas.empty(); ++y) {
            for (int x = 0; x <= cellsX; ++x) {
                const auto worldX = float(cellX0 + x - border) * mapXYFactor;
                const auto worldY = float(cellY0 + y - border) * mapXYFactor;
                const auto* water = waterLocator.waterAt(waterAreas, worldX, worldY);
                if (water && heightAt(cellX0 + x, cellY0 + y) < waterLocator.waterHeight(*water)) {
                    wet.at(std::size_t(y) * std::size_t(cellsX + 1) + std::size_t(x)) = 1;
                }
            }
        }
        const auto wetAt = [&](int x, int y) {
            return wet.at(std::size_t(y) * std::size_t(cellsX + 1) + std::size_t(x)) != 0;
        };
        const CliffRule cliffRule;
        SnapshotPassability snapshotPassability;
        snapshotPassability.grid = grid;
        snapshotPassability.rows.assign(std::size_t(rows), std::string(std::size_t(columns), '.'));
        for (int y = 0; y < cellsY; ++y) {
            for (int x = 0; x < cellsX; ++x) {
                auto& mark = snapshotPassability.rows.at(std::size_t(y / grid)).at(std::size_t(x / grid));
                const bool stored = cliffRule.cliffState(terrain, cellX0 + x, cellY0 + y);
                snapshotPassability.paintedCells +=
                    stored != cliffRule.isCliffFromHeights(terrain, cellX0 + x, cellY0 + y);
                if (stored) {
                    ++snapshotPassability.cliffCells;
                    mark = '#';
                } else if (wetAt(x, y) || wetAt(x + 1, y) || wetAt(x, y + 1) || wetAt(x + 1, y + 1)) {
                    ++snapshotPassability.waterCells;
                    if (mark != '#') {
                        mark = '~';
                    }
                } else {
                    ++snapshotPassability.clearCells;
                }
            }
        }
        mapSnapshot.passability = std::move(snapshotPassability);
    }
}
