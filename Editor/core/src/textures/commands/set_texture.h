#pragma once

#include <string>

namespace end_editor {

    // "terrain.texture\t<class>": the Terrain.ini texture class Paint and Fill use.
    struct SetTexture {
        std::string texture;

        bool operator==(const SetTexture&) const = default;
    };
}
