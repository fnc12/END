#pragma once

#include "model/preview_model.h"
#include "render/preview_playback.h"

#include <glm/glm.hpp>

namespace end_editor::client {

    // The preview's orbit camera around the model's bind-pose bounds (the game's world has z up); the model is scaled
    // about its origin (its feet), as the game scales it.
    class PreviewCamera {
      public:
        // OpenGL's clip space.
        glm::mat4
        viewProjection(const PreviewModel& previewModel, const PreviewPlayback& previewPlayback, float aspect) const;

        glm::vec3 eye(const PreviewModel& previewModel, const PreviewPlayback& previewPlayback) const;
    };
}
