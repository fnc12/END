#pragma once

#include <string>

namespace end_editor::agent {

    // A Terrain.ini type a map can be painted with (terrain_textures): GET /terrain/textures.
    struct TerrainTexture {
        std::string name;
        std::string texture;
        std::string terrainClass;
        bool blendEdges = false;
        bool restrictConstruction = false;
        bool available = false;

        bool operator==(const TerrainTexture&) const = default;
    };
}
