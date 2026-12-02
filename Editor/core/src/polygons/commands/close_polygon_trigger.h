#pragma once

namespace end_editor {

    // "polygon.close": the polygon trigger being drawn (the polygon tool's right clicks) is made.
    struct ClosePolygonTrigger {
        bool operator==(const ClosePolygonTrigger&) const = default;
    };
}
