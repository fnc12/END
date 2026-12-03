#pragma once

namespace end_editor::agent {

    // The open map's passability bits (map_terrain_data): cells stored as impassable (what the game
    // uses), cells the engine's rule from heights makes cliffs, and the cells where the two differ.
    // GET /map/terrain.
    struct TerrainPassability {
        int storedCliffCells = 0;
        int ruleCliffCells = 0;
        int paintedCells = 0;

        bool operator==(const TerrainPassability&) const = default;
    };
}
