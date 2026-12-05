#pragma once

#include "agent/model/terrain_water.h"

#include <optional>
#include <string>

namespace end_editor::agent {

    // One point of the open map's terrain: GET /map/terrain/at. x, y: the world position asked for
    // (units from the playable area's corner); cell_x, cell_y: the cell under it (border included);
    // ground_height: the ground there (world units, bilinear like the game's); texture_class: the
    // Terrain.ini class of the cell's base tile ("" none); blend_texture_class, extra_blend_texture_class:
    // the classes laid over it ("" none); restrict_construction: the base class's RestrictConstruction
    // (nothing can be built there in the game); the cell's indices as BlendTileData holds them; cliff: the stored passability bit (impassable: what the game uses); cliff_from_heights:
    // what the engine's rule from heights says; cliff_texture_class: the class whose texture is stretched over
    // the cell (its cliff info's, "" none: not stretched); playable: inside the playable area (boundary 0);
    // terrainWater: the water area the point is in (none: no water area holds it).
    struct TerrainPoint {
        double x = 0;
        double y = 0;
        int cellX = 0;
        int cellY = 0;
        double groundHeight = 0;
        std::string textureClass;
        std::string blendTextureClass;
        std::string extraBlendTextureClass;
        bool restrictConstruction = false;
        int tileIndex = 0;
        int blendTileIndex = 0;
        int extraBlendTileIndex = 0;
        int cliffInfoIndex = 0;
        bool cliff = false;
        bool cliffFromHeights = false;
        std::string cliffTextureClass;
        bool playable = false;
        std::optional<TerrainWater> terrainWater;

        bool operator==(const TerrainPoint&) const = default;
    };
}
