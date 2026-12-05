#include "agent/json/catalog_json.h"

#include <nlohmann/json.hpp>

#include <array>
#include <cstdio>
#include <string>

namespace end_editor::agent {

    void to_json(Json& json, const MapEntry& mapEntry) {
        json = Json::object();
        json["path"] = mapEntry.path;
        json["name"] = mapEntry.name;
        json["source"] = mapEntry.source;
    }

    void from_json(const Json& json, MapEntry& mapEntry) {
        json.at("path").get_to(mapEntry.path);
        json.at("name").get_to(mapEntry.name);
        json.at("source").get_to(mapEntry.source);
    }

    void to_json(Json& json, const TemplateEntry& templateEntry) {
        json = Json::object();
        json["name"] = templateEntry.name;
        json["side"] = templateEntry.side;
        json["kind_of"] = templateEntry.kindOf;
        json["editor_sorting"] = templateEntry.editorSorting;
        json["buildable"] = templateEntry.buildable;
        json["model"] = templateEntry.model;
    }

    void from_json(const Json& json, TemplateEntry& templateEntry) {
        json.at("name").get_to(templateEntry.name);
        json.at("side").get_to(templateEntry.side);
        json.at("kind_of").get_to(templateEntry.kindOf);
        json.at("editor_sorting").get_to(templateEntry.editorSorting);
        json.at("buildable").get_to(templateEntry.buildable);
        json.at("model").get_to(templateEntry.model);
    }

    void to_json(Json& json, const TerrainTexture& terrainTexture) {
        json = Json::object();
        json["name"] = terrainTexture.name;
        json["texture"] = terrainTexture.texture;
        json["class"] = terrainTexture.terrainClass;
        json["blend_edges"] = terrainTexture.blendEdges;
        json["restrict_construction"] = terrainTexture.restrictConstruction;
        json["available"] = terrainTexture.available;
        json["tiles"] = terrainTexture.tiles;
        json["tile_width"] = terrainTexture.tileWidth;
        if (terrainTexture.color >= 0) {
            std::array<char, 16> color{};
            std::snprintf(color.data(), color.size(), "#%06x", unsigned(terrainTexture.color));
            json["color"] = std::string(color.data());
        } else {
            json["color"] = nullptr;
        }
        json["help"] = terrainTexture.help;
        json["map_cells"] = terrainTexture.mapCells;
        json["fits"] = terrainTexture.fits;
        if (terrainTexture.refusedBy.empty()) {
            json["refused_by"] = nullptr;
        } else {
            json["refused_by"] = terrainTexture.refusedBy;
        }
    }

    void from_json(const Json& json, TerrainTexture& terrainTexture) {
        json.at("name").get_to(terrainTexture.name);
        json.at("texture").get_to(terrainTexture.texture);
        json.at("class").get_to(terrainTexture.terrainClass);
        json.at("blend_edges").get_to(terrainTexture.blendEdges);
        json.at("restrict_construction").get_to(terrainTexture.restrictConstruction);
        json.at("available").get_to(terrainTexture.available);
        json.at("tiles").get_to(terrainTexture.tiles);
        json.at("tile_width").get_to(terrainTexture.tileWidth);
        terrainTexture.color = -1;
        if (!json.at("color").is_null()) {
            terrainTexture.color = int(std::stoul(json.at("color").get<std::string>().substr(1), nullptr, 16));
        }
        json.at("help").get_to(terrainTexture.help);
        json.at("map_cells").get_to(terrainTexture.mapCells);
        json.at("fits").get_to(terrainTexture.fits);
        terrainTexture.refusedBy.clear();
        if (!json.at("refused_by").is_null()) {
            json.at("refused_by").get_to(terrainTexture.refusedBy);
        }
    }

    void to_json(Json& json, const TerrainTextureUsage& terrainTextureUsage) {
        json = Json::object();
        json["atlas_percent"] = terrainTextureUsage.atlasPercent;
        json["atlas_slots"] = terrainTextureUsage.atlasSlots;
        json["atlas_area"] = terrainTextureUsage.atlasArea;
        json["atlas_area_total"] = terrainTextureUsage.atlasAreaTotal;
        json["atlas_fits"] = terrainTextureUsage.atlasFits;
        json["source_tiles"] = terrainTextureUsage.sourceTiles;
        json["texture_classes"] = terrainTextureUsage.textureClasses;
        json["blend_tiles"] = terrainTextureUsage.blendTiles;
        json["closest_limit"] = terrainTextureUsage.closestLimit;
        json["closest_percent"] = terrainTextureUsage.closestPercent;
    }

    void from_json(const Json& json, TerrainTextureUsage& terrainTextureUsage) {
        json.at("atlas_percent").get_to(terrainTextureUsage.atlasPercent);
        json.at("atlas_slots").get_to(terrainTextureUsage.atlasSlots);
        json.at("atlas_area").get_to(terrainTextureUsage.atlasArea);
        json.at("atlas_area_total").get_to(terrainTextureUsage.atlasAreaTotal);
        json.at("atlas_fits").get_to(terrainTextureUsage.atlasFits);
        json.at("source_tiles").get_to(terrainTextureUsage.sourceTiles);
        json.at("texture_classes").get_to(terrainTextureUsage.textureClasses);
        json.at("blend_tiles").get_to(terrainTextureUsage.blendTiles);
        json.at("closest_limit").get_to(terrainTextureUsage.closestLimit);
        json.at("closest_percent").get_to(terrainTextureUsage.closestPercent);
    }

    void to_json(Json& json, const NewMapDefaults& newMapDefaults) {
        json = Json::object();
        json["width"] = newMapDefaults.width;
        json["height"] = newMapDefaults.height;
        json["border"] = newMapDefaults.border;
        json["base_height"] = newMapDefaults.baseHeight;
        json["texture"] = newMapDefaults.texture;
        json["start_positions"] = newMapDefaults.startPositions;
        json["water_height"] = newMapDefaults.waterHeight;
        json["sides"] = newMapDefaults.sides;
        json["largest_side"] = newMapDefaults.largestSide;
        json["size_presets"] = newMapDefaults.sizePresets;
        json["transfer_limit"] = newMapDefaults.transferLimit;
    }

    void from_json(const Json& json, NewMapDefaults& newMapDefaults) {
        json.at("width").get_to(newMapDefaults.width);
        json.at("height").get_to(newMapDefaults.height);
        json.at("border").get_to(newMapDefaults.border);
        json.at("base_height").get_to(newMapDefaults.baseHeight);
        json.at("texture").get_to(newMapDefaults.texture);
        json.at("start_positions").get_to(newMapDefaults.startPositions);
        json.at("water_height").get_to(newMapDefaults.waterHeight);
        json.at("sides").get_to(newMapDefaults.sides);
        json.at("largest_side").get_to(newMapDefaults.largestSide);
        json.at("size_presets").get_to(newMapDefaults.sizePresets);
        json.at("transfer_limit").get_to(newMapDefaults.transferLimit);
    }
}
