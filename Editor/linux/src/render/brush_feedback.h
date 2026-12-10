#pragma once

#include <glm/glm.hpp>

namespace end_editor::client {

    // A height tool's brush under the cursor (world units): full inside `radius`, fading out to radius + feather; a
    // texture tool's cells (no feather).
    struct BrushFeedback {
        glm::vec2 center{0, 0};
        float radius = 0;
        float feather = 0;
        bool square = false;

        bool operator==(const BrushFeedback&) const = default;
    };
}
