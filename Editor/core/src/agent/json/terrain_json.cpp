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
        json["tile_index"] = terrainPoint.tileIndex;
        json["blend_tile_index"] = terrainPoint.blendTileIndex;
        json["extra_blend_tile_index"] = terrainPoint.extraBlendTileIndex;
        json["cliff_info_index"] = terrainPoint.cliffInfoIndex;
        json["cliff"] = terrainPoint.cliff;
        json["cliff_from_heights"] = terrainPoint.cliffFromHeights;
        json["playable"] = terrainPoint.playable;
    }

    void from_json(const Json& json, TerrainPoint& terrainPoint) {
        json.at("x").get_to(terrainPoint.x);
        json.at("y").get_to(terrainPoint.y);
        json.at("cell_x").get_to(terrainPoint.cellX);
        json.at("cell_y").get_to(terrainPoint.cellY);
        json.at("ground_height").get_to(terrainPoint.groundHeight);
        json.at("texture_class").get_to(terrainPoint.textureClass);
        json.at("tile_index").get_to(terrainPoint.tileIndex);
        json.at("blend_tile_index").get_to(terrainPoint.blendTileIndex);
        json.at("extra_blend_tile_index").get_to(terrainPoint.extraBlendTileIndex);
        json.at("cliff_info_index").get_to(terrainPoint.cliffInfoIndex);
        json.at("cliff").get_to(terrainPoint.cliff);
        json.at("cliff_from_heights").get_to(terrainPoint.cliffFromHeights);
        json.at("playable").get_to(terrainPoint.playable);
    }
}
