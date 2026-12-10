#include "render/map_camera.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace end_editor::client;
using Catch::Approx;

namespace {
    // A flat map 100 x 100 samples (1000 world units inside a border of 0), 10 units high everywhere.
    MapScene flat() {
        MapScene mapScene;
        mapScene.width = 101;
        mapScene.height = 101;
        mapScene.heights.assign(101 * 101, 16);
        mapScene.playable = {0, 0, 1000, 1000};
        return mapScene;
    }
}

TEST_CASE("the camera frames the playable area from the south", "[camera]") {
    const auto mapScene = flat();
    MapCamera mapCamera;
    mapCamera.frame(mapScene);
    CHECK(mapCamera.target.x == Approx(500));
    CHECK(mapCamera.target.y == Approx(500));
    CHECK(mapCamera.target.z == Approx(10));
    CHECK(mapCamera.eye().y < mapCamera.target.y);
}

TEST_CASE("the ground under the view's middle is the camera's target", "[camera]") {
    const auto mapScene = flat();
    MapCamera mapCamera;
    mapCamera.frame(mapScene);
    const glm::vec2 size(800, 600);
    const auto ground = mapCamera.groundPoint(size / 2.0f, size, mapScene);
    REQUIRE(ground);
    CHECK(ground->x == Approx(500).margin(0.5));
    CHECK(ground->y == Approx(500).margin(0.5));
    CHECK(ground->z == Approx(10));
    // And back: where that ground point shows in the view.
    const auto point = mapCamera.viewPoint(*ground, size);
    REQUIRE(point);
    CHECK(point->x == Approx(400).margin(0.5));
    CHECK(point->y == Approx(300).margin(0.5));
    // Above the horizon: no ground.
    mapCamera.pitch = 0.15f;
    CHECK_FALSE(mapCamera.groundPoint(glm::vec2(400, 0), size, mapScene));
}

TEST_CASE("the wheel zooms around the ground under the cursor", "[camera]") {
    const auto mapScene = flat();
    MapCamera mapCamera;
    mapCamera.frame(mapScene);
    const glm::vec2 size(800, 600);
    const glm::vec2 cursor(600, 400);
    const auto before = mapCamera.groundPoint(cursor, size, mapScene);
    REQUIRE(before);
    const float distance = mapCamera.distance;
    mapCamera.zoom(0.5f, cursor, size, mapScene);
    CHECK(mapCamera.distance == Approx(distance * 0.5f));
    const auto after = mapCamera.groundPoint(cursor, size, mapScene);
    REQUIRE(after);
    CHECK(after->x == Approx(before->x).margin(0.5));
    CHECK(after->y == Approx(before->y).margin(0.5));
}

TEST_CASE("a drag pans the ground with the cursor and turning keeps the tilt in its range", "[camera]") {
    const auto mapScene = flat();
    MapCamera mapCamera;
    mapCamera.frame(mapScene);
    const auto target = mapCamera.target;
    mapCamera.pan(100, 0, 600);
    // Looking north, a drag to the right moves the target west.
    CHECK(mapCamera.target.x < target.x);
    CHECK(mapCamera.target.y == Approx(target.y));
    mapCamera.rotate(0, 1000);
    CHECK(mapCamera.pitch == Approx(1.53f));
    mapCamera.rotate(0, -1000);
    CHECK(mapCamera.pitch == Approx(0.15f));
}
