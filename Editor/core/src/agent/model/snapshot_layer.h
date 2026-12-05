#pragma once

namespace end_editor::agent {

    // A layer of GET /map/snapshot (END-TERRAIN-EDITOR-DESIGN.md 4.4). Built so far: the water areas, the
    // heights and the passability; the others of the design (textures, areas, objects, starts, players)
    // come with their terrain phases.
    enum class SnapshotLayer {
        water,
        heights,
        passability,
    };
}
