#pragma once

#include <glm/glm.hpp>

namespace end_editor::client {

    // A map model's bounds in its own space (map_models), and whether it can be drawn (ready, with parts).
    struct ModelBounds {
        glm::vec3 low{-1, -1, -1};
        glm::vec3 high{1, 1, 1};
        bool drawable = false;
    };
}
