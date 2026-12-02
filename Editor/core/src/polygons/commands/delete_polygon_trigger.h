#pragma once

#include <cstdint>

namespace end_editor {

    // "polygon.delete\t<id>"
    struct DeletePolygonTrigger {
        std::int32_t id = 0;

        bool operator==(const DeletePolygonTrigger&) const = default;
    };
}
