#pragma once

#include <cstdint>
#include <vector>

namespace end_editor {

    // map_terrain_data (one row, id 1): the open map's terrain model (terrain/map_terrain.h) beyond the
    // heights, which are the map row's. The per-cell blobs (tile_indexes, blend_tile_indexes,
    // extra_blend_indexes, cliff_info_indexes) are width x height int16 (little endian), rows from
    // south to north, as MapTerrain holds them; cell_cliff_state is the passability bits,
    // rows of (width + 7) / 8 bytes. stored_cliff_cells: cells whose bit is set (impassable, what the
    // game uses); rule_cliff_cells: cells the engine's rule from heights makes cliffs; painted_cells:
    // cells where the two differ (painted by hand in WorldBuilder, or older map versions).
    // repaired_indices: per-cell indices the file holds out of range (the engine reads them as 0).
    // blend_tile_tiles: the tile index (blendNdx) of each blend tile record, int32, [0] unused: which
    // texture a blend lays over a cell. cliff_info_tiles: the tile index of each cliff info, int32, [0]
    // unused: which texture is stretched over a cell.
    struct MapTerrainDataRow {
        std::int64_t id = 1;
        int heightMapVersion = 0;
        int blendTileVersion = 0;
        int bitmapTileCount = 0;
        int blendTileCount = 0;
        int cliffInfoCount = 0;
        int edgeTileCount = 0;
        int repairedIndices = 0;
        int storedCliffCells = 0;
        int ruleCliffCells = 0;
        int paintedCells = 0;
        std::vector<char> tileIndexes;
        std::vector<char> blendTileIndexes;
        std::vector<char> extraBlendTileIndexes;
        std::vector<char> cliffInfoIndexes;
        std::vector<char> cellCliffState;
        std::vector<char> blendTileTiles;
        std::vector<char> cliffInfoTiles;
    };
}
