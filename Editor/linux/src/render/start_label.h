#pragma once

#include <glm/glm.hpp>

#include <cstdint>

namespace end_editor::client {

    // A start waypoint's label as the view places it this frame: `anchor` (pixels, origin top left) is the
    // waypoint's top, where the label's pointer touches it.
    struct StartLabel {
        int start = 0;
        std::int64_t object = 0;
        int color = 0xFFFFFF;
        glm::vec2 anchor{0, 0};
    };
}
