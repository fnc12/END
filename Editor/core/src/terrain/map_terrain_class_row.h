#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // map_terrain_classes: the open map's texture classes (edge = 0) and edge texture classes (edge = 1)
    // of BlendTileData, in file order (`position` from 0 within each kind). name: the Terrain.ini
    // TerrainType; first_tile, num_tiles, width: where its tiles are in the map's tile list; cells:
    // the cells whose base texture is one of its tiles (0 for an edge class).
    struct MapTerrainClassRow {
        std::int64_t id = 0;
        int position = 0;
        bool edge = false;
        std::string name;
        int firstTile = 0;
        int numTiles = 0;
        int width = 0;
        int cells = 0;
    };
}
