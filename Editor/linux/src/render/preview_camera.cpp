#include "render/preview_camera.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace end_editor::client {

    namespace {
        constexpr float fieldOfViewY = 0.75f;

        float radiusOf(const PreviewModel& previewModel) {
            return std::max(glm::length(previewModel.boundsHigh() - previewModel.boundsLow()) * 0.5f, 0.01f);
        }
    }

    glm::vec3 PreviewCamera::eye(const PreviewModel& previewModel, const PreviewPlayback& previewPlayback) const {
        const auto center = (previewModel.boundsLow() + previewModel.boundsHigh()) * 0.5f;
        const float distance = radiusOf(previewModel) * 2.6f * previewPlayback.zoom;
        return center + distance * glm::vec3(std::cos(previewPlayback.pitch) * std::cos(previewPlayback.yaw),
                                             std::cos(previewPlayback.pitch) * std::sin(previewPlayback.yaw),
                                             std::sin(previewPlayback.pitch));
    }

    glm::mat4 PreviewCamera::viewProjection(const PreviewModel& previewModel,
                                            const PreviewPlayback& previewPlayback,
                                            float aspect) const {
        const auto center = (previewModel.boundsLow() + previewModel.boundsHigh()) * 0.5f;
        const float radius = radiusOf(previewModel);
        const float distance = radius * 2.6f * previewPlayback.zoom;
        const auto view = glm::lookAt(this->eye(previewModel, previewPlayback), center, glm::vec3(0, 0, 1));
        const auto scale = glm::scale(glm::mat4(1), glm::vec3(std::max(previewPlayback.scale, 0.01f)));
        const auto projection = glm::perspective(fieldOfViewY,
                                                 aspect,
                                                 std::max(distance - radius * 3, distance * 0.01f),
                                                 distance + radius * 3);
        return projection * view * scale;
    }
}
