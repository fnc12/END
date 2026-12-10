#include "render/map_camera.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace end_editor::client {

    glm::vec3 MapCamera::eye() const {
        return this->target + this->distance * glm::vec3(std::cos(this->pitch) * std::cos(this->yaw),
                                                         std::cos(this->pitch) * std::sin(this->yaw),
                                                         std::sin(this->pitch));
    }

    glm::mat4 MapCamera::viewProjection(float aspect) const {
        const auto view = glm::lookAt(this->eye(), this->target, glm::vec3(0, 0, 1));
        const auto projection =
            glm::perspective(fieldOfViewY, aspect, std::max(this->distance * 0.02f, 1.0f), this->distance * 6 + 5000);
        return projection * view;
    }

    void MapCamera::frame(const MapScene& mapScene, bool top) {
        const auto rectangle = mapScene.playableOrWhole();
        const glm::vec2 center{(rectangle.at(0) + rectangle.at(2)) / 2, (rectangle.at(1) + rectangle.at(3)) / 2};
        this->target = glm::vec3(center, mapScene.groundHeight(center.x, center.y));
        this->yaw = -glm::pi<float>() / 2;
        this->pitch = top ? 1.5f : 0.85f;
        const float size = std::max(rectangle.at(2) - rectangle.at(0), rectangle.at(3) - rectangle.at(1));
        this->distance = size * 0.5f / std::tan(fieldOfViewY / 2) * (top ? 1.05f : 1.15f);
    }

    void MapCamera::frame(const MapPolygonTrigger& mapPolygonTrigger, const MapScene& mapScene) {
        const auto center = mapPolygonTrigger.center();
        this->target = glm::vec3(center.at(0), center.at(1), mapScene.groundHeight(center.at(0), center.at(1)));
        this->yaw = -glm::pi<float>() / 2;
        this->pitch = 1.1f;
        const auto& row = mapPolygonTrigger.mapPolygonRow;
        const float size = std::max(std::max(float(row.x1 - row.x0), float(row.y1 - row.y0)), 60.0f);
        this->distance = std::clamp(size * 0.5f / std::tan(fieldOfViewY / 2) * 1.6f, 40.0f, 30000.0f);
    }

    void MapCamera::pan(float deltaX, float deltaY, float viewHeight) {
        const float scale = 2 * this->distance * std::tan(fieldOfViewY / 2) / std::max(viewHeight, 1.0f);
        const glm::vec3 forward{-std::cos(this->yaw), -std::sin(this->yaw), 0};
        const glm::vec3 right{forward.y, -forward.x, 0};
        this->target -= right * deltaX * scale;
        this->target += forward * deltaY * scale / std::max(std::sin(this->pitch), 0.35f);
    }

    void MapCamera::rotate(float deltaX, float deltaY) {
        this->yaw -= deltaX * 0.01f;
        this->pitch = std::clamp(this->pitch + deltaY * 0.01f, 0.15f, 1.53f);
    }

    void MapCamera::zoom(float factor) {
        this->distance = std::clamp(this->distance * factor, 40.0f, 30000.0f);
    }

    void MapCamera::zoom(float factor, glm::vec2 point, glm::vec2 size, const MapScene& mapScene) {
        const auto before = this->groundPoint(point, size, mapScene);
        this->zoom(factor);
        if (!before) {
            return;
        }
        // The ray through the point now meets the level of that ground point elsewhere; moving the camera sideways
        // by the difference brings it back exactly.
        const auto [origin, direction] = this->ray(point, size);
        if (std::abs(direction.z) <= 1e-4f) {
            return;
        }
        const auto after = origin + direction * ((before->z - origin.z) / direction.z);
        this->target.x += before->x - after.x;
        this->target.y += before->y - after.y;
    }

    std::optional<glm::vec3> MapCamera::groundPoint(glm::vec2 point, glm::vec2 size, const MapScene& mapScene) const {
        if (mapScene.isEmpty()) {
            return std::nullopt;
        }
        const auto [origin, direction] = this->ray(point, size);
        const auto above = [&](float along) {
            const auto position = origin + direction * along;
            return position.z > mapScene.groundHeight(position.x, position.y);
        };
        const float step = std::max(this->distance / 400, 2.0f);
        float along = 0;
        std::optional<float> hit;
        while (along < this->distance * 8 + 5000) {
            if (!above(along + step)) {
                hit = along + step;
                break;
            }
            along += step;
        }
        if (!hit) {
            return std::nullopt;
        }
        float low = along;
        float high = *hit;
        for (int iteration = 0; iteration < 24; ++iteration) {
            const float middle = (low + high) / 2;
            if (above(middle)) {
                low = middle;
            } else {
                high = middle;
            }
        }
        const auto position = origin + direction * high;
        const auto extent = mapScene.extent();
        if (position.x < extent.at(0) || position.y < extent.at(1) || position.x > extent.at(2) ||
            position.y > extent.at(3)) {
            return std::nullopt;
        }
        return glm::vec3(position.x, position.y, mapScene.groundHeight(position.x, position.y));
    }

    std::optional<glm::vec2> MapCamera::viewPoint(glm::vec3 world, glm::vec2 size) const {
        const auto clip = this->viewProjection(size.x / std::max(size.y, 1.0f)) * glm::vec4(world, 1);
        if (clip.w <= 0) {
            return std::nullopt;
        }
        return glm::vec2((clip.x / clip.w + 1) / 2 * size.x, (1 - clip.y / clip.w) / 2 * size.y);
    }

    std::pair<glm::vec3, glm::vec3> MapCamera::ray(glm::vec2 point, glm::vec2 size) const {
        const float x = point.x / std::max(size.x, 1.0f) * 2 - 1;
        const float y = 1 - point.y / std::max(size.y, 1.0f) * 2;
        const auto inverse = glm::inverse(this->viewProjection(size.x / std::max(size.y, 1.0f)));
        const auto unproject = [&](float depth) {
            const auto position = inverse * glm::vec4(x, y, depth, 1);
            return glm::vec3(position) / position.w;
        };
        const auto nearPoint = unproject(-1);
        const auto farPoint = unproject(1);
        return {nearPoint, glm::normalize(farPoint - nearPoint)};
    }
}
