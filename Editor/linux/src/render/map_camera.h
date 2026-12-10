#pragma once

#include "model/map_polygon_trigger.h"
#include "model/map_scene.h"

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include <optional>
#include <utility>

namespace end_editor::client {

    // The map view's camera, as the other clients' (macOS MapViewState, Windows MapCamera): an orbit around a ground
    // target, z up. View coordinates are pixels of the view with the origin top left.
    class MapCamera {
      public:
        glm::vec3 target{0, 0, 0};
        // The camera south of the target, looking north.
        float yaw = -glm::pi<float>() / 2;
        float pitch = 0.85f;
        float distance = 1000;

        static constexpr float fieldOfViewY = 0.8f;

        glm::vec3 eye() const;

        // OpenGL's clip space (depth -1..1).
        glm::mat4 viewProjection(float aspect) const;

        // Frames the playable area from the south (`top`: from above).
        void frame(const MapScene& mapScene, bool top = false);

        // Frames a polygon trigger from the south (the list's Frame).
        void frame(const MapPolygonTrigger& mapPolygonTrigger, const MapScene& mapScene);

        // A drag in pixels: the ground under the cursor follows it.
        void pan(float deltaX, float deltaY, float viewHeight);

        void rotate(float deltaX, float deltaY);

        void zoom(float factor);

        // Zoom around the ground under `point`: it stays under the cursor; off the terrain around the middle.
        void zoom(float factor, glm::vec2 point, glm::vec2 size, const MapScene& mapScene);

        // Where the ray through a point of the view meets the terrain (marched over the height map, then refined by
        // bisection); nothing when it misses the map.
        std::optional<glm::vec3> groundPoint(glm::vec2 point, glm::vec2 size, const MapScene& mapScene) const;

        // Where a world point shows in the view; nothing behind the camera.
        std::optional<glm::vec2> viewPoint(glm::vec3 world, glm::vec2 size) const;

        // The world ray (origin, direction) through a point of the view.
        std::pair<glm::vec3, glm::vec3> ray(glm::vec2 point, glm::vec2 size) const;
    };
}
