#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // terrain_textures: the game's Terrain.ini types (TerrainType), what a new map is painted with, in file
    // order. available: its TGA is in the game's files (Art/Terrain/<texture>); a new map refuses one that
    // is not.
    struct TerrainTextureRow {
        std::int64_t id = 0;
        std::string name;
        std::string texture;
        std::string terrainClass;
        bool blendEdges = false;
        bool restrictConstruction = false;
        bool available = false;
    };
}
