#pragma once

#include <string>

namespace end_editor {

    // "water.height\t<name>\t<height>": the height of a water area, on every point (WorldBuilder's
    // water options set them all).
    struct SetWaterHeight {
        std::string name;
        float height = 0;

        bool operator==(const SetWaterHeight&) const = default;
    };
}
