#include "agent/json/terrain_json.h"

#include <nlohmann/json.hpp>

namespace end_editor::agent {

    void to_json(Json& json, const TerrainBoundary& terrainBoundary) {
        json = Json::object();
        json["x"] = terrainBoundary.x;
        json["y"] = terrainBoundary.y;
    }

    void from_json(const Json& json, TerrainBoundary& terrainBoundary) {
        json.at("x").get_to(terrainBoundary.x);
        json.at("y").get_to(terrainBoundary.y);
    }

    void to_json(Json& json, const TerrainTextureClass& terrainTextureClass) {
        json = Json::object();
        json["name"] = terrainTextureClass.name;
        json["first_tile"] = terrainTextureClass.firstTile;
        json["num_tiles"] = terrainTextureClass.numTiles;
        json["width"] = terrainTextureClass.width;
        json["cells"] = terrainTextureClass.cells;
    }

    void from_json(const Json& json, TerrainTextureClass& terrainTextureClass) {
        json.at("name").get_to(terrainTextureClass.name);
        json.at("first_tile").get_to(terrainTextureClass.firstTile);
        json.at("num_tiles").get_to(terrainTextureClass.numTiles);
        json.at("width").get_to(terrainTextureClass.width);
        json.at("cells").get_to(terrainTextureClass.cells);
    }

    void to_json(Json& json, const TerrainPassability& terrainPassability) {
        json = Json::object();
        json["stored_cliff_cells"] = terrainPassability.storedCliffCells;
        json["rule_cliff_cells"] = terrainPassability.ruleCliffCells;
        json["painted_cells"] = terrainPassability.paintedCells;
    }

    void from_json(const Json& json, TerrainPassability& terrainPassability) {
        json.at("stored_cliff_cells").get_to(terrainPassability.storedCliffCells);
        json.at("rule_cliff_cells").get_to(terrainPassability.ruleCliffCells);
        json.at("painted_cells").get_to(terrainPassability.paintedCells);
    }

    void to_json(Json& json, const TerrainSummary& terrainSummary) {
        json = Json::object();
        json["height_map_version"] = terrainSummary.heightMapVersion;
        json["blend_tile_version"] = terrainSummary.blendTileVersion;
        json["width"] = terrainSummary.width;
        json["height"] = terrainSummary.height;
        json["border"] = terrainSummary.border;
        json["boundaries"] = terrainSummary.boundaries;
        json["lowest_height"] = terrainSummary.lowestHeight;
        json["highest_height"] = terrainSummary.highestHeight;
        json["bitmap_tile_count"] = terrainSummary.bitmapTileCount;
        json["blend_tile_count"] = terrainSummary.blendTileCount;
        json["cliff_info_count"] = terrainSummary.cliffInfoCount;
        json["edge_tile_count"] = terrainSummary.edgeTileCount;
        json["repaired_indices"] = terrainSummary.repairedIndices;
        json["texture_classes"] = terrainSummary.textureClasses;
        json["edge_texture_classes"] = terrainSummary.edgeTextureClasses;
        json["passability"] = terrainSummary.terrainPassability;
    }

    void from_json(const Json& json, TerrainSummary& terrainSummary) {
        json.at("height_map_version").get_to(terrainSummary.heightMapVersion);
        json.at("blend_tile_version").get_to(terrainSummary.blendTileVersion);
        json.at("width").get_to(terrainSummary.width);
        json.at("height").get_to(terrainSummary.height);
        json.at("border").get_to(terrainSummary.border);
        json.at("boundaries").get_to(terrainSummary.boundaries);
        json.at("lowest_height").get_to(terrainSummary.lowestHeight);
        json.at("highest_height").get_to(terrainSummary.highestHeight);
        json.at("bitmap_tile_count").get_to(terrainSummary.bitmapTileCount);
        json.at("blend_tile_count").get_to(terrainSummary.blendTileCount);
        json.at("cliff_info_count").get_to(terrainSummary.cliffInfoCount);
        json.at("edge_tile_count").get_to(terrainSummary.edgeTileCount);
        json.at("repaired_indices").get_to(terrainSummary.repairedIndices);
        json.at("texture_classes").get_to(terrainSummary.textureClasses);
        json.at("edge_texture_classes").get_to(terrainSummary.edgeTextureClasses);
        json.at("passability").get_to(terrainSummary.terrainPassability);
    }

    void to_json(Json& json, const TerrainPoint& terrainPoint) {
        json = Json::object();
        json["x"] = terrainPoint.x;
        json["y"] = terrainPoint.y;
        json["cell_x"] = terrainPoint.cellX;
        json["cell_y"] = terrainPoint.cellY;
        json["ground_height"] = terrainPoint.groundHeight;
        json["texture_class"] = terrainPoint.textureClass;
        json["blend_texture_class"] = terrainPoint.blendTextureClass;
        json["extra_blend_texture_class"] = terrainPoint.extraBlendTextureClass;
        json["restrict_construction"] = terrainPoint.restrictConstruction;
        json["tile_index"] = terrainPoint.tileIndex;
        json["blend_tile_index"] = terrainPoint.blendTileIndex;
        json["extra_blend_tile_index"] = terrainPoint.extraBlendTileIndex;
        json["cliff_info_index"] = terrainPoint.cliffInfoIndex;
        json["cliff"] = terrainPoint.cliff;
        json["cliff_from_heights"] = terrainPoint.cliffFromHeights;
        json["cliff_texture_class"] = terrainPoint.cliffTextureClass;
        json["playable"] = terrainPoint.playable;
        if (terrainPoint.terrainWater) {
            json["water"] = *terrainPoint.terrainWater;
        } else {
            json["water"] = nullptr;
        }
    }

    void from_json(const Json& json, TerrainPoint& terrainPoint) {
        json.at("x").get_to(terrainPoint.x);
        json.at("y").get_to(terrainPoint.y);
        json.at("cell_x").get_to(terrainPoint.cellX);
        json.at("cell_y").get_to(terrainPoint.cellY);
        json.at("ground_height").get_to(terrainPoint.groundHeight);
        json.at("texture_class").get_to(terrainPoint.textureClass);
        json.at("blend_texture_class").get_to(terrainPoint.blendTextureClass);
        json.at("extra_blend_texture_class").get_to(terrainPoint.extraBlendTextureClass);
        json.at("restrict_construction").get_to(terrainPoint.restrictConstruction);
        json.at("tile_index").get_to(terrainPoint.tileIndex);
        json.at("blend_tile_index").get_to(terrainPoint.blendTileIndex);
        json.at("extra_blend_tile_index").get_to(terrainPoint.extraBlendTileIndex);
        json.at("cliff_info_index").get_to(terrainPoint.cliffInfoIndex);
        json.at("cliff").get_to(terrainPoint.cliff);
        json.at("cliff_from_heights").get_to(terrainPoint.cliffFromHeights);
        json.at("cliff_texture_class").get_to(terrainPoint.cliffTextureClass);
        json.at("playable").get_to(terrainPoint.playable);
        terrainPoint.terrainWater.reset();
        if (!json.at("water").is_null()) {
            terrainPoint.terrainWater = json.at("water").get<TerrainWater>();
        }
    }

    void to_json(Json& json, const TerrainWater& terrainWater) {
        json = Json::object();
        json["id"] = terrainWater.id;
        json["name"] = terrainWater.name;
        json["river"] = terrainWater.river;
        json["height"] = terrainWater.height;
        json["underwater"] = terrainWater.underwater;
    }

    void from_json(const Json& json, TerrainWater& terrainWater) {
        json.at("id").get_to(terrainWater.id);
        json.at("name").get_to(terrainWater.name);
        json.at("river").get_to(terrainWater.river);
        json.at("height").get_to(terrainWater.height);
        json.at("underwater").get_to(terrainWater.underwater);
    }

    void to_json(Json& json, const SnapshotInfo& snapshotInfo) {
        json = Json::object();
        json["name"] = snapshotInfo.name;
        json["width"] = snapshotInfo.width;
        json["height"] = snapshotInfo.height;
        json["border"] = snapshotInfo.border;
        json["playable"] = Json::array(
            {snapshotInfo.playableX0, snapshotInfo.playableY0, snapshotInfo.playableX1, snapshotInfo.playableY1});
        json["lowest_height"] = snapshotInfo.lowestHeight;
        json["highest_height"] = snapshotInfo.highestHeight;
    }

    void from_json(const Json& json, SnapshotInfo& snapshotInfo) {
        json.at("name").get_to(snapshotInfo.name);
        json.at("width").get_to(snapshotInfo.width);
        json.at("height").get_to(snapshotInfo.height);
        json.at("border").get_to(snapshotInfo.border);
        const auto& playable = json.at("playable");
        playable.at(0).get_to(snapshotInfo.playableX0);
        playable.at(1).get_to(snapshotInfo.playableY0);
        playable.at(2).get_to(snapshotInfo.playableX1);
        playable.at(3).get_to(snapshotInfo.playableY1);
        json.at("lowest_height").get_to(snapshotInfo.lowestHeight);
        json.at("highest_height").get_to(snapshotInfo.highestHeight);
    }

    void to_json(Json& json, const SnapshotWaterArea& snapshotWaterArea) {
        json = Json::object();
        json["id"] = snapshotWaterArea.id;
        json["name"] = snapshotWaterArea.name;
        json["river"] = snapshotWaterArea.river;
        json["height"] = snapshotWaterArea.height;
        json["points"] = snapshotWaterArea.points;
        json["cells_under_water"] = snapshotWaterArea.cellsUnderWater;
    }

    void from_json(const Json& json, SnapshotWaterArea& snapshotWaterArea) {
        json.at("id").get_to(snapshotWaterArea.id);
        json.at("name").get_to(snapshotWaterArea.name);
        json.at("river").get_to(snapshotWaterArea.river);
        json.at("height").get_to(snapshotWaterArea.height);
        json.at("points").get_to(snapshotWaterArea.points);
        json.at("cells_under_water").get_to(snapshotWaterArea.cellsUnderWater);
    }

    void to_json(Json& json, const SnapshotHeights& snapshotHeights) {
        json = Json::object();
        json["grid"] = snapshotHeights.grid;
        json["origin"] = Json::array({snapshotHeights.originX, snapshotHeights.originY});
        json["columns"] = snapshotHeights.columns;
        json["rows"] = snapshotHeights.rows;
        json["lowest"] = snapshotHeights.lowest;
        json["mean"] = snapshotHeights.mean;
        json["highest"] = snapshotHeights.highest;
    }

    void from_json(const Json& json, SnapshotHeights& snapshotHeights) {
        json.at("grid").get_to(snapshotHeights.grid);
        json.at("origin").at(0).get_to(snapshotHeights.originX);
        json.at("origin").at(1).get_to(snapshotHeights.originY);
        json.at("columns").get_to(snapshotHeights.columns);
        json.at("rows").get_to(snapshotHeights.rows);
        json.at("lowest").get_to(snapshotHeights.lowest);
        json.at("mean").get_to(snapshotHeights.mean);
        json.at("highest").get_to(snapshotHeights.highest);
    }

    void to_json(Json& json, const SnapshotPassability& snapshotPassability) {
        json = Json::object();
        json["grid"] = snapshotPassability.grid;
        json["rows"] = snapshotPassability.rows;
        json["cliff_cells"] = snapshotPassability.cliffCells;
        json["water_cells"] = snapshotPassability.waterCells;
        json["clear_cells"] = snapshotPassability.clearCells;
        json["painted_cells"] = snapshotPassability.paintedCells;
    }

    void from_json(const Json& json, SnapshotPassability& snapshotPassability) {
        json.at("grid").get_to(snapshotPassability.grid);
        json.at("rows").get_to(snapshotPassability.rows);
        json.at("cliff_cells").get_to(snapshotPassability.cliffCells);
        json.at("water_cells").get_to(snapshotPassability.waterCells);
        json.at("clear_cells").get_to(snapshotPassability.clearCells);
        json.at("painted_cells").get_to(snapshotPassability.paintedCells);
    }

    void to_json(Json& json, const SnapshotTextureKey& snapshotTextureKey) {
        json = Json::object();
        json["key"] = snapshotTextureKey.key;
        json["name"] = snapshotTextureKey.name;
        json["cells"] = snapshotTextureKey.cells;
        json["restrict_construction"] = snapshotTextureKey.restrictConstruction;
    }

    void from_json(const Json& json, SnapshotTextureKey& snapshotTextureKey) {
        json.at("key").get_to(snapshotTextureKey.key);
        json.at("name").get_to(snapshotTextureKey.name);
        json.at("cells").get_to(snapshotTextureKey.cells);
        json.at("restrict_construction").get_to(snapshotTextureKey.restrictConstruction);
    }

    void to_json(Json& json, const SnapshotTextures& snapshotTextures) {
        json = Json::object();
        json["grid"] = snapshotTextures.grid;
        json["rows"] = snapshotTextures.rows;
        json["legend"] = snapshotTextures.legend;
    }

    void from_json(const Json& json, SnapshotTextures& snapshotTextures) {
        json.at("grid").get_to(snapshotTextures.grid);
        json.at("rows").get_to(snapshotTextures.rows);
        json.at("legend").get_to(snapshotTextures.legend);
    }

    void to_json(Json& json, const MapSnapshot& mapSnapshot) {
        json = Json::object();
        json["info"] = mapSnapshot.snapshotInfo;
        if (mapSnapshot.heights) {
            json["heights"] = *mapSnapshot.heights;
        }
        if (mapSnapshot.passability) {
            json["passability"] = *mapSnapshot.passability;
        }
        if (mapSnapshot.textures) {
            json["textures"] = *mapSnapshot.textures;
        }
        if (mapSnapshot.water) {
            auto water = Json::object();
            water["areas"] = *mapSnapshot.water;
            water["cells_under_water"] = mapSnapshot.cellsUnderWater;
            json["water"] = std::move(water);
        }
    }

    void from_json(const Json& json, MapSnapshot& mapSnapshot) {
        json.at("info").get_to(mapSnapshot.snapshotInfo);
        mapSnapshot.water.reset();
        mapSnapshot.cellsUnderWater = 0;
        mapSnapshot.heights.reset();
        mapSnapshot.passability.reset();
        mapSnapshot.textures.reset();
        if (json.contains("textures")) {
            mapSnapshot.textures = json.at("textures").get<SnapshotTextures>();
        }
        if (json.contains("heights")) {
            mapSnapshot.heights = json.at("heights").get<SnapshotHeights>();
        }
        if (json.contains("passability")) {
            mapSnapshot.passability = json.at("passability").get<SnapshotPassability>();
        }
        if (json.contains("water")) {
            mapSnapshot.water = json.at("water").at("areas").get<std::vector<SnapshotWaterArea>>();
            json.at("water").at("cells_under_water").get_to(mapSnapshot.cellsUnderWater);
        }
    }
}
