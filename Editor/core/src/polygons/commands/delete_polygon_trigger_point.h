#pragma once

#include <cstdint>

namespace end_editor {

    // "polygon.delete_point\t<id>\t<index>": refused when it would leave fewer than three points.
    struct DeletePolygonTriggerPoint {
        std::int32_t id = 0;
        int index = 0;

        bool operator==(const DeletePolygonTriggerPoint&) const = default;
    };
}
