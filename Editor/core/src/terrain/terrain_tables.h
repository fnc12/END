#pragma once

#include "terrain/map_blend_tile.h"
#include "terrain/map_cliff_info.h"
#include "terrain/map_texture_class.h"
#include "terrain/terrain_index_repair.h"

#include <cstdint>
#include <vector>

namespace end_editor {

    // A copy of a MapTerrain's tables (texture classes, blend tiles, cliff infos and their counts):
    // small, so an undo step keeps them whole.
    struct TerrainTables {
        std::int32_t bitmapTileCount = 0;
        std::int32_t edgeTileCount = 0;
        std::vector<MapTextureClass> textureClasses;
        std::vector<MapTextureClass> edgeTextureClasses;
        std::vector<MapBlendTile> blendTiles;
        std::vector<MapCliffInfo> cliffInfos;
        std::vector<TerrainIndexRepair> repairedIndexes;

        bool operator==(const TerrainTables&) const = default;
    };
}
