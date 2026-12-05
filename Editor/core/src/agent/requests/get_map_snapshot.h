#pragma once

#include "agent/model/snapshot_layer.h"
#include "agent/model/snapshot_region.h"

#include <optional>
#include <vector>

namespace end_editor::agent {

    // GET /map/snapshot?layers=<list>[&grid=<cells>][&region=x0,y0,x1,y1]: the map as structure
    // (END-TERRAIN-EDITOR-DESIGN.md 4.4), its info and each layer asked for (all built ones without
    // `layers`); the heights and passability in blocks of `grid` cells (none: at most 64 blocks on the
    // longer side) over the region (none: the playable area).
    struct GetMapSnapshot {
        std::vector<SnapshotLayer> snapshotLayers;
        std::optional<int> grid;
        std::optional<SnapshotRegion> snapshotRegion;
    };
}
