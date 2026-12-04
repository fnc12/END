#pragma once

#include "agent/model/snapshot_layer.h"

#include <vector>

namespace end_editor::agent {

    // GET /map/snapshot?layers=<list>: the map as structure (END-TERRAIN-EDITOR-DESIGN.md 4.4), its info
    // and each layer asked for (all built ones without `layers`).
    struct GetMapSnapshot {
        std::vector<SnapshotLayer> snapshotLayers;
    };
}
