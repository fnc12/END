#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <string>

namespace end_editor::client {

    // A polygon trigger's name as the view places it this frame: centered on `anchor` (pixels), in its layer color.
    struct PolygonLabel {
        std::int64_t id = 0;
        std::string text;
        int color = 0xFFC740;
        glm::vec2 anchor{0, 0};
    };
}
