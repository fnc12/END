#pragma once

#include "terrain/map_terrain.h"
#include "terrain/terrain_block.h"
#include "terrain/terrain_rectangle.h"
#include "terrain/terrain_tables.h"

#include <cstdint>
#include <vector>

namespace end_editor {

    // Copies parts of a MapTerrain for the undo history and puts them back (END-TERRAIN-EDITOR-DESIGN.md
    // 5, "Undo memory"): blocks of 32 x 32 samples and cells, and the tables whole.
    class TerrainBlockCopier {
      public:
        static constexpr std::int32_t blockSize = 32;

        // The blocks a rectangle covers (clipped to the map), row by row, without their data.
        std::vector<TerrainBlock> blocksCovering(const MapTerrain& terrain,
                                                 const TerrainRectangle& terrainRectangle) const;

        // The block's data as the terrain holds it now (blockX and blockY say which).
        void copy(const MapTerrain& terrain, TerrainBlock& terrainBlock) const;

        void restore(MapTerrain& terrain, const TerrainBlock& terrainBlock) const;

        TerrainTables copyTables(const MapTerrain& terrain) const;

        void restoreTables(MapTerrain& terrain, const TerrainTables& terrainTables) const;
    };
}
