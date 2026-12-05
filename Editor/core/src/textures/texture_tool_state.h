#pragma once

#include <string>

namespace end_editor {

    // The texture tools' settings (a part of MapEditor::State, the map_editor row): the texture Paint and
    // Fill use (a Terrain.ini name, WorldBuilder's foreground texture), "" none chosen. The brush is the
    // height tools' (shape and width; Paint has no feather, like WorldBuilder's tile tools).
    struct TextureToolState {
        std::string texture;

        bool operator==(const TextureToolState&) const = default;
    };
}
