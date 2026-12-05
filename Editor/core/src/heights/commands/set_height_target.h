#pragma once

namespace end_editor {

    // "terrain.target\t<height>": the height plateau pulls the ground to, world units 0..159.375.
    struct SetHeightTarget {
        float height = 0;

        bool operator==(const SetHeightTarget&) const = default;
    };
}
