#pragma once

#include "render/brush_feedback.h"
#include "render/ramp_feedback.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace end_editor::client {

    // What the renderer draws over the map besides the store's objects: the selection, the gesture in progress, the
    // points waiting for input, the polygon trigger layer and the one being drawn, the tools' brush and ramp, the
    // passability overlay.
    struct MapOverlay {
        std::vector<std::int64_t> selection;
        std::string gesture;
        glm::vec2 drag{0, 0};
        std::optional<glm::vec2> roadStart;
        std::optional<glm::vec2> pending;
        // The polygon triggers: the layer (or the polygon tool), the water areas' outlines, the selected one and its
        // selected point, where a gesture on it started, the points being drawn.
        bool polygonsVisible = false;
        bool waterVisible = false;
        std::optional<std::int64_t> selectedPolygon;
        int selectedPoint = -1;
        glm::vec2 polygonPress{0, 0};
        std::vector<glm::vec2> draft;
        std::optional<BrushFeedback> brush;
        std::optional<RampFeedback> ramp;
        bool passability = false;

        bool operator==(const MapOverlay&) const = default;
    };
}
