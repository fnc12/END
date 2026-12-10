#pragma once

#include <glm/glm.hpp>

namespace end_editor::client {

    // The ramp being dragged: from its first end to the cursor, its width (world units).
    struct RampFeedback {
        glm::vec2 from{0, 0};
        glm::vec2 to{0, 0};
        float width = 0;

        bool operator==(const RampFeedback&) const = default;
    };
}
