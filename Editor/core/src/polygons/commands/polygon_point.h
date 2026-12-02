#pragma once

namespace end_editor {

    // A ground point of a command (world units): x, y on the map (commands::Point). A polygon
    // trigger's point gets its height from the ground (or the water area's height).
    struct PolygonPoint {
        float x = 0;
        float y = 0;

        bool operator==(const PolygonPoint&) const = default;
    };
}
