#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // "polygon.rename\t<id>\t<name>": refused when another polygon trigger or a waypoint has the name.
    struct RenamePolygonTrigger {
        std::int32_t id = 0;
        std::string name;

        bool operator==(const RenamePolygonTrigger&) const = default;
    };
}
