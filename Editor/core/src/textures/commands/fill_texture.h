#pragma once

#include <string>

namespace end_editor {

    // "terrain.fill\t<x>,<y>\t<class>[\treplace]": WorldBuilder's flood fill from the cell under the point;
    // `replace` changes every cell of that cell's class on the map. One undo step.
    struct FillTexture {
        float x = 0;
        float y = 0;
        std::string texture;
        bool replace = false;

        bool operator==(const FillTexture&) const = default;
    };
}
