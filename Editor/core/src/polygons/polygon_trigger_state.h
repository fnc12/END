#pragma once

#include "polygons/commands/polygon_point.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace end_editor {

    // The user's polygon triggers in the map view (a part of MapEditor::State, the map_editor row):
    // whether the layer is shown, the selected one, the one being drawn with the polygon tool.
    struct PolygonTriggerState {
        bool shown = false;
        std::optional<std::int32_t> selected;  // its id (m_triggerID)
        int point = -1;  // the selected point of it (Delete removes it), -1 none
        std::vector<PolygonPoint> draft;  // the points of the one being drawn, in order
        // The one being drawn is a water area at this height (the water tool), none an area.
        std::optional<std::int32_t> draftWater;
        // Where a gesture on the selected one started (a point inserted on an edge starts there).
        PolygonPoint press;

        bool operator==(const PolygonTriggerState&) const = default;
    };
}
