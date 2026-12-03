#pragma once

#include "terrain/map_blend_tile.h"
#include "terrain/map_cliff_info.h"
#include "terrain/map_texture_class.h"
#include "terrain/terrain_boundary.h"
#include "terrain/terrain_index_repair.h"

#include <cstdint>
#include <vector>

namespace end_editor {

    // The terrain of a map: the HeightMapData and BlendTileData chunks as the engine holds them after
    // reading (WorldHeightMap.cpp, ParseHeightMapData and ParseBlendTileData; the names in the comments
    // are the engine's members). Every per-sample and per-cell array is width x height, rows from south
    // (y = 0) to north; a cell (x, y) is the square between samples (x, y) and (x + 1, y + 1).
    // TerrainDecoder reads it, TerrainEncoder writes it (HeightMapData version 4, BlendTileData version
    // 8, what WorldBuilder writes), and what the engine reads but does not model is kept too, so an
    // unchanged terrain is written back byte for byte.
    struct MapTerrain {
        // HeightMapData.
        std::uint16_t heightMapVersion = 0;  // as read
        std::int32_t width = 0;  // m_width: samples per row, the border included
        std::int32_t height = 0;  // m_height
        std::int32_t border = 0;  // m_borderSize: samples outside the playable area on each side
        std::vector<TerrainBoundary> boundaries;  // m_boundaries
        std::vector<std::uint8_t> heights;  // m_data: 0..255, a step is MAP_HEIGHT_SCALE world units

        // BlendTileData; blendTileVersion 0: the map has none.
        std::uint16_t blendTileVersion = 0;  // as read
        // m_tileNdxes: the base texture (bits 2.. the source tile, bit 0 the east half, bit 1 the north
        // half of it); m_blendTileNdxes, m_extraBlendTileNdxes: 0 or a blend tile laid over it;
        // m_cliffInfoNdxes: 0 or the cliff info of a stretched cell.
        std::vector<std::int16_t> tileIndexes;
        std::vector<std::int16_t> blendTileIndexes;
        std::vector<std::int16_t> extraBlendTileIndexes;
        std::vector<std::int16_t> cliffInfoIndexes;
        // m_cellCliffState: one bit per cell, set = impassable (a cliff for the pathfinder), rows of
        // (width + 7) / 8 bytes, the cell's bit is 1 << (x & 7) of byte x >> 3 (getCliffState).
        std::vector<std::uint8_t> cellCliffState;
        std::int32_t bitmapTileCount = 0;  // m_numBitmapTiles
        std::int32_t edgeTileCount = 0;  // m_numEdgeTiles (version 4)
        std::vector<MapTextureClass> textureClasses;  // m_textureClasses
        std::vector<MapTextureClass> edgeTextureClasses;  // m_edgeTextureClasses (version 4)
        // m_blendedTiles, m_numBlendedTiles of them: [0] is unused (a cell's index 0 is "none").
        std::vector<MapBlendTile> blendTiles;
        // m_cliffInfo, m_numCliffInfo of them: [0] is the default (a cell's index 0 is "not stretched").
        // Some shipped maps say 0 of either; the table is then empty and every cell's index is 0.
        std::vector<MapCliffInfo> cliffInfos;
        // Indices the file holds out of range, reset to 0 above like the engine does (TerrainIndexRepair).
        std::vector<TerrainIndexRepair> repairedIndexes;

        bool operator==(const MapTerrain&) const = default;
    };
}
