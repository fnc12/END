#pragma once

#include "terrain/terrain_cell_layer.h"

#include <cstddef>
#include <cstdint>

namespace end_editor {

    // A per-cell index the file holds out of its table's range. The engine resets it to 0 after reading
    // the map (WorldHeightMap.cpp, "patch bad maps"), and so does the decoder; the value the file held
    // is kept here so that an unchanged terrain is written back byte for byte. A tool that writes the
    // cell's index drops the repair.
    struct TerrainIndexRepair {
        TerrainCellLayer terrainCellLayer = TerrainCellLayer::blendTile;
        std::size_t cell = 0;
        std::int16_t value = 0;

        bool operator==(const TerrainIndexRepair&) const = default;
    };
}
