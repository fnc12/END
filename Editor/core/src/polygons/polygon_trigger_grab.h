#pragma once

namespace end_editor {

    // What a press on the map takes hold of on the selected polygon trigger: one of its points, a
    // point inserted on one of its edges, the whole polygon (inside it), or nothing.
    enum class PolygonTriggerGrab {
        none,
        point,
        insert,
        move,
    };
}
