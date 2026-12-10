#pragma once

#include <glm/glm.hpp>

namespace end_editor::client {

    // One drawn copy of a model: where it stands (its transform), its owner's color, its template's ColorTint. The
    // layout the model shader's per-instance attributes read (96 bytes).
    struct ModelInstance {
        glm::mat4 transform{1};
        glm::vec4 color{1, 1, 1, 1};
        glm::vec4 tint{1, 1, 1, 1};
    };
}
