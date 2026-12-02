#pragma once

#include "polygon_point.h"

#include <cstdint>

namespace end_editor {

    // "polygon.move\t<id>\t<dx>\t<dy>": the whole polygon by an offset (its heights stay, like
    // WorldBuilder's MovePolygonUndoable).
    struct MovePolygonTrigger {
        std::int32_t id = 0;
        PolygonPoint offset;

        bool operator==(const MovePolygonTrigger&) const = default;
    };
}
