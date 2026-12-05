#pragma once

#include "agent/json/json.h"
#include "agent/model/map_entry.h"
#include "agent/model/new_map_defaults.h"
#include "agent/model/terrain_texture.h"
#include "agent/model/terrain_texture_usage.h"
#include "agent/model/template_entry.h"

// What the game data lists: GET /maps, /templates, /terrain/textures and /new_map.
namespace end_editor::agent {

    void to_json(Json& json, const MapEntry& mapEntry);

    void from_json(const Json& json, MapEntry& mapEntry);

    void to_json(Json& json, const TemplateEntry& templateEntry);

    void from_json(const Json& json, TemplateEntry& templateEntry);

    void to_json(Json& json, const TerrainTexture& terrainTexture);

    void from_json(const Json& json, TerrainTexture& terrainTexture);

    void to_json(Json& json, const TerrainTextureUsage& terrainTextureUsage);

    void from_json(const Json& json, TerrainTextureUsage& terrainTextureUsage);

    void to_json(Json& json, const NewMapDefaults& newMapDefaults);

    void from_json(const Json& json, NewMapDefaults& newMapDefaults);
}
