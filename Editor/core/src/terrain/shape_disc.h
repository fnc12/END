#pragma once

namespace end_editor {

    // "disc:<x>,<y>,<radius>": a circle on the ground (world units from the playable area's corner).
    struct ShapeDisc {
        float x = 0;
        float y = 0;
        float radius = 0;

        bool operator==(const ShapeDisc&) const = default;
    };
}
