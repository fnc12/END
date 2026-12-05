#pragma once

#include "agent/model/map_snapshot.h"
#include "agent/model/snapshot_layer.h"
#include "agent/requests/get_map_snapshot.h"
#include "agent/model/terrain_point.h"
#include "agent/model/terrain_summary.h"

#include <optional>
#include <vector>

namespace end_editor::agent {

    // Reads the open map's terrain model.
    class TerrainReader {
      public:
        virtual ~TerrainReader() = default;

        // None without an open map.
        virtual std::optional<TerrainSummary> terrainSummary() const = 0;

        // None without an open map or when the point is outside it (border included).
        virtual std::optional<TerrainPoint> terrainPoint(double x, double y) const = 0;

        // The map as structure with the layers asked for; none without an open map.
        virtual std::optional<MapSnapshot> mapSnapshot(const GetMapSnapshot& getMapSnapshot) const = 0;
    };
}
