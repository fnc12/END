#pragma once

#include <cstdint>
#include <optional>

namespace end_editor {

    // "polygon.select[\t<id>[\t<point>]]": the polygon trigger shown selected on the map (and the
    // point Delete removes); no id selects none. Selecting one clears the objects' selection.
    struct SelectPolygonTrigger {
        std::optional<std::int32_t> id;
        int point = -1;

        bool operator==(const SelectPolygonTrigger&) const = default;
    };
}
