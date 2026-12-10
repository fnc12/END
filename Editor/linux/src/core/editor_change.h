#pragma once

#include "storage.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace end_editor::client {

    // The map_editor row changed: what the user is doing (tool, note, picker, gesture...), the selection when it
    // changed, the points of the polygon trigger being drawn.
    struct EditorChange {
        MapEditorRow mapEditorRow;
        std::optional<std::vector<std::int64_t>> selection;
        std::vector<MapPolygonDraftRow> draft;
    };
}
