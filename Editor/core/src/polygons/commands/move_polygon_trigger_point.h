#pragma once

#include "polygon_point.h"

#include <cstdint>

namespace end_editor {

    // "polygon.move_point\t<id>\t<index>\t<x>\t<y>": one point to another place.
    struct MovePolygonTriggerPoint {
        std::int32_t id = 0;
        int index = 0;
        PolygonPoint polygonPoint;

        bool operator==(const MovePolygonTriggerPoint&) const = default;
    };
}
