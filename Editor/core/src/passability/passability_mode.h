#pragma once

namespace end_editor {

    // What the passability tools give a cell's stored bit (BlendTileData's m_cellCliffState, what the game's
    // pathfinder reads): passable (clear), impassable (a cliff: no ground unit enters), or fromHeights: the
    // engine's rule (setCellCliffFlagFromHeights, "auto" in the commands). WorldBuilder's Passable and
    // Impassable buttons of its texture panel (TerrainMaterial: m_paintingPassable).
    enum class PassabilityMode {
        passable,
        impassable,
        fromHeights,
    };
}
