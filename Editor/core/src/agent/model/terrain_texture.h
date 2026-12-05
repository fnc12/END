#pragma once

#include <string>

namespace end_editor::agent {

    // A Terrain.ini type a map can be painted with (terrain_textures): GET /terrain/textures. tiles,
    // tileWidth: its tiles as WorldBuilder counts them (0 when the game has no image); color: its average
    // 0xRRGGBB, -1 none; help: its "?"; mapCells: the open map's cells whose base texture it is; fits: the
    // open map has it or could take it now; refusedBy: else the limit it would pass ("source_tiles",
    // "texture_classes", "atlas_space"; map_texture_refusals).
    struct TerrainTexture {
        std::string name;
        std::string texture;
        std::string terrainClass;
        bool blendEdges = false;
        bool restrictConstruction = false;
        bool available = false;
        int tiles = 0;
        int tileWidth = 0;
        int color = -1;
        std::string help;
        int mapCells = 0;
        bool fits = true;
        std::string refusedBy;

        bool operator==(const TerrainTexture&) const = default;
    };
}
