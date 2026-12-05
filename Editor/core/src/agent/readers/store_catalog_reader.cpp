#include "agent/readers/store_catalog_reader.h"

#include <string>

namespace end_editor::agent {

    StoreCatalogReader::StoreCatalogReader(Storage& storage) : storage(storage) {}

    std::vector<MapEntry> StoreCatalogReader::maps(std::string_view search) const {
        using namespace sqlite_orm;
        const auto pattern = "%" + std::string(search) + "%";  // LIKE: ASCII letters without case
        std::vector<MapEntry> mapEntries;
        for (auto& mapListRow: this->storage.iterate<MapListRow>(
                 where(like(&MapListRow::path, pattern) || like(&MapListRow::name, pattern)),
                 order_by(&MapListRow::path))) {
            mapEntries.push_back(
                MapEntry{std::move(mapListRow.path), std::move(mapListRow.name), std::move(mapListRow.source)});
        }
        return mapEntries;
    }

    std::vector<TemplateEntry> StoreCatalogReader::templates(std::string_view search) const {
        using namespace sqlite_orm;
        const auto pattern = "%" + std::string(search) + "%";
        std::vector<TemplateEntry> templateEntries;
        for (auto& objectRow:
             this->storage.iterate<ObjectRow>(where(like(&ObjectRow::name, pattern)), order_by(&ObjectRow::name))) {
            templateEntries.push_back(TemplateEntry{std::move(objectRow.name),
                                                    std::move(objectRow.side),
                                                    std::move(objectRow.kindOf),
                                                    std::move(objectRow.editorSorting),
                                                    std::move(objectRow.buildable),
                                                    std::move(objectRow.model)});
        }
        return templateEntries;
    }

    std::vector<TerrainTexture> StoreCatalogReader::terrainTextures(std::string_view search) const {
        using namespace sqlite_orm;
        const auto pattern = "%" + std::string(search) + "%";
        std::vector<TerrainTexture> terrainTextures;
        for (auto& terrainTextureRow: this->storage.iterate<TerrainTextureRow>(
                 where(like(&TerrainTextureRow::name, pattern) || like(&TerrainTextureRow::terrainClass, pattern)),
                 order_by(&TerrainTextureRow::id))) {
            // The open map's cells of it (map_terrain_classes; a name the map lists twice, both).
            const auto mapCells = this->storage.select(sum(&MapTerrainClassRow::cells),
                                                       where(c(&MapTerrainClassRow::edge) == false and
                                                             c(&MapTerrainClassRow::name) == terrainTextureRow.name));
            TerrainTexture terrainTexture{std::move(terrainTextureRow.name),
                                          std::move(terrainTextureRow.texture),
                                          std::move(terrainTextureRow.terrainClass),
                                          terrainTextureRow.blendEdges,
                                          terrainTextureRow.restrictConstruction,
                                          terrainTextureRow.available,
                                          terrainTextureRow.tiles,
                                          terrainTextureRow.tileWidth,
                                          terrainTextureRow.color,
                                          std::move(terrainTextureRow.help),
                                          0};
            if (!mapCells.empty() && mapCells.front()) {
                terrainTexture.mapCells = int(*mapCells.front());
            }
            const auto refusals = this->storage.select(&MapTextureRefusalRow::textureLimit,
                                                       where(c(&MapTextureRefusalRow::name) == terrainTexture.name),
                                                       limit(1));
            if (!refusals.empty()) {
                terrainTexture.fits = false;
                terrainTexture.refusedBy = refusals.front();
            }
            terrainTextures.push_back(std::move(terrainTexture));
        }
        return terrainTextures;
    }

    std::optional<TerrainTextureUsage> StoreCatalogReader::terrainTextureUsage() const {
        const auto mapTextureUsageRow = this->storage.get_pointer<MapTextureUsageRow>(1);
        if (!mapTextureUsageRow) {
            return std::nullopt;
        }
        return TerrainTextureUsage{mapTextureUsageRow->atlasPercent,
                                   mapTextureUsageRow->atlasSlots,
                                   mapTextureUsageRow->atlasArea,
                                   mapTextureUsageRow->atlasAreaTotal,
                                   mapTextureUsageRow->atlasFits,
                                   mapTextureUsageRow->sourceTiles,
                                   mapTextureUsageRow->textureClasses,
                                   mapTextureUsageRow->blendTiles,
                                   mapTextureUsageRow->closestLimit,
                                   mapTextureUsageRow->closestPercent};
    }

    std::optional<NewMapDefaults> StoreCatalogReader::newMapDefaults() const {
        const auto newMapRow = this->storage.get_pointer<NewMapRow>(1);
        if (!newMapRow) {
            return std::nullopt;
        }
        NewMapDefaults newMapDefaults;
        newMapDefaults.width = newMapRow->width;
        newMapDefaults.height = newMapRow->height;
        newMapDefaults.border = newMapRow->border;
        newMapDefaults.baseHeight = newMapRow->baseHeight;
        newMapDefaults.texture = newMapRow->texture;
        newMapDefaults.startPositions = newMapRow->startPositions;
        newMapDefaults.waterHeight = newMapRow->waterHeight;
        newMapDefaults.sides = newMapRow->sides;
        newMapDefaults.largestSide = newMapRow->largestSide;
        std::string_view presets = newMapRow->sizePresets;
        while (!presets.empty()) {
            const auto comma = presets.find(',');
            newMapDefaults.sizePresets.push_back(std::stoi(std::string(presets.substr(0, comma))));
            presets.remove_prefix(comma == std::string_view::npos ? presets.size() : comma + 1);
        }
        newMapDefaults.transferLimit = newMapRow->transferLimit;
        return newMapDefaults;
    }
}
