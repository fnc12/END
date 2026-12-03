#pragma once

#include "agent/json/json.h"
#include "agent/model/terrain_boundary.h"
#include "agent/model/terrain_passability.h"
#include "agent/model/terrain_point.h"
#include "agent/model/terrain_summary.h"
#include "agent/model/terrain_texture_class.h"

// GET /map/terrain, GET /map/terrain/at.
namespace end_editor::agent {

    void to_json(Json& json, const TerrainBoundary& terrainBoundary);

    void from_json(const Json& json, TerrainBoundary& terrainBoundary);

    void to_json(Json& json, const TerrainTextureClass& terrainTextureClass);

    void from_json(const Json& json, TerrainTextureClass& terrainTextureClass);

    void to_json(Json& json, const TerrainPassability& terrainPassability);

    void from_json(const Json& json, TerrainPassability& terrainPassability);

    void to_json(Json& json, const TerrainSummary& terrainSummary);

    void from_json(const Json& json, TerrainSummary& terrainSummary);

    void to_json(Json& json, const TerrainPoint& terrainPoint);

    void from_json(const Json& json, TerrainPoint& terrainPoint);
}
