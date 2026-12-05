#pragma once

#include "terrain/terrain_block.h"
#include "terrain/terrain_tables.h"

#include <optional>
#include <vector>

namespace end_editor {

    // What one undo step changed of the terrain (MapDocument): the blocks it touched as they were
    // before its first change and as they are after it (the same blocks, in the same order), and the
    // tables when it changed them.
    struct TerrainChange {
        std::vector<TerrainBlock> before;
        std::vector<TerrainBlock> after;
        std::optional<TerrainTables> tablesBefore;
        std::optional<TerrainTables> tablesAfter;
        // Whether it changed the textures: the tables, or a cell's base tile, blend, extra blend or cliff
        // info (MapDocument::texturesEdited).
        bool textures = false;
    };
}
