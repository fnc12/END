#pragma once

#include "agent/model/snapshot_info.h"
#include "agent/model/snapshot_water_area.h"

#include <optional>
#include <vector>

namespace end_editor::agent {

    // GET /map/snapshot: the map as structure, its info and the layers asked for.
    struct MapSnapshot {
        SnapshotInfo snapshotInfo;
        std::optional<std::vector<SnapshotWaterArea>> water;  // the "water" layer when asked for
        int cellsUnderWater = 0;  // playable cells the pathfinder makes water (any water area), with "water"

        bool operator==(const MapSnapshot&) const = default;
    };
}
