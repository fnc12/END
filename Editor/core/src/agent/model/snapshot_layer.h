#pragma once

namespace end_editor::agent {

    // A layer of GET /map/snapshot (END-TERRAIN-EDITOR-DESIGN.md 4.4). Built so far: the water areas;
    // the others of the design (heights, textures, passability, areas, objects, starts, players) come
    // with their terrain phases.
    enum class SnapshotLayer {
        water,
    };
}
