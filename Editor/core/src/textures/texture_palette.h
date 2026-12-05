#pragma once

#include "textures/global_texture_class.h"

#include <vector>

namespace end_editor {

    // What the texture tools paint with, from the opened game: Terrain.ini's types whose TGA the game has
    // (WorldBuilder's m_globalTextureClasses, in file order) and GameData's Use3WayTerrainBlends.
    struct TexturePalette {
        std::vector<GlobalTextureClass> globalTextureClasses;
        bool use3WayTerrainBlends = true;

        bool operator==(const TexturePalette&) const = default;
    };
}
