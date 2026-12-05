#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace end_editor {

    // terrain_textures: the game's Terrain.ini types (TerrainType), what a new map and the texture tools
    // paint with, in file order. available: its TGA is in the game's files (Art/Terrain/<texture>); a new
    // map and the tools refuse one that is not. tiles, tile_width: its tiles as WorldBuilder counts them (64 x
    // 64 pixels, the largest square of at most 10 x 10), 0 when not available. color: its average color
    // 0xRRGGBB (-1 none); thumbnail: 64 x 64 RGBA rows from the top, the palette's swatch (empty none). help:
    // the "?" of the type (its Class, BlendEdges, RestrictConstruction in words).
    struct TerrainTextureRow {
        std::int64_t id = 0;
        std::string name;
        std::string texture;
        std::string terrainClass;
        bool blendEdges = false;
        bool restrictConstruction = false;
        bool available = false;
        int tiles = 0;
        int tileWidth = 0;
        int color = -1;
        std::vector<char> thumbnail;
        std::string help;
    };
}
