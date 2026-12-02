#pragma once

#include "polygon_point.h"

#include <cstdint>

namespace end_editor {

    // "polygon.insert_point\t<id>\t<index>\t<x>\t<y>": a new point that becomes point <index>
    // (0 .. the point count; the count adds it after the last).
    struct InsertPolygonTriggerPoint {
        std::int32_t id = 0;
        int index = 0;
        PolygonPoint polygonPoint;

        bool operator==(const InsertPolygonTriggerPoint&) const = default;
    };
}
