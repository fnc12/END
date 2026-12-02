#pragma once

namespace end_editor {

    // "placement.polygon": the polygon tool; each right click on the ground adds a point of a new
    // polygon trigger, a right click on its first point (or polygon.close) makes it.
    struct UsePolygonTriggerTool {
        bool operator==(const UsePolygonTriggerTool&) const = default;
    };
}
