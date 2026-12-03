#pragma once

#include <string>

namespace end_editor::agent {

    // A texture class of the open map's BlendTileData (map_terrain_classes): its Terrain.ini name,
    // where its tiles are in the map's tile list, and the cells whose base texture it is. GET /map/terrain.
    struct TerrainTextureClass {
        std::string name;
        int firstTile = 0;
        int numTiles = 0;
        int width = 0;
        int cells = 0;

        bool operator==(const TerrainTextureClass&) const = default;
    };
}
