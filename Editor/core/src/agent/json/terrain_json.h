#pragma once

#include "agent/json/json.h"
#include "agent/model/map_snapshot.h"
#include "agent/model/snapshot_info.h"
#include "agent/model/snapshot_water_area.h"
#include "agent/model/terrain_boundary.h"
#include "agent/model/terrain_passability.h"
#include "agent/model/terrain_point.h"
#include "agent/model/terrain_summary.h"
#include "agent/model/terrain_texture_class.h"
#include "agent/model/terrain_water.h"

// GET /map/terrain, GET /map/terrain/at, GET /map/snapshot.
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

    void to_json(Json& json, const TerrainWater& terrainWater);

    void from_json(const Json& json, TerrainWater& terrainWater);

    void to_json(Json& json, const SnapshotInfo& snapshotInfo);

    void from_json(const Json& json, SnapshotInfo& snapshotInfo);

    void to_json(Json& json, const SnapshotWaterArea& snapshotWaterArea);

    void from_json(const Json& json, SnapshotWaterArea& snapshotWaterArea);

    void to_json(Json& json, const SnapshotHeights& snapshotHeights);

    void from_json(const Json& json, SnapshotHeights& snapshotHeights);

    void to_json(Json& json, const SnapshotPassability& snapshotPassability);

    void from_json(const Json& json, SnapshotPassability& snapshotPassability);

    void to_json(Json& json, const SnapshotTextureKey& snapshotTextureKey);

    void from_json(const Json& json, SnapshotTextureKey& snapshotTextureKey);

    void to_json(Json& json, const SnapshotTextures& snapshotTextures);

    void from_json(const Json& json, SnapshotTextures& snapshotTextures);

    void to_json(Json& json, const MapSnapshot& mapSnapshot);

    void from_json(const Json& json, MapSnapshot& mapSnapshot);
}
