#pragma once

#include <string>

namespace end_editor::agent {

    // One entry of the "textures" layer's legend: the character its blocks show, the texture class (the
    // Terrain.ini name), how many cells of the region show it as their base texture, and its
    // RestrictConstruction (nothing can be built over it in the game).
    struct SnapshotTextureKey {
        std::string key;
        std::string name;
        int cells = 0;
        bool restrictConstruction = false;

        bool operator==(const SnapshotTextureKey&) const = default;
    };
}
