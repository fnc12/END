#include "model/map_scene.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace end_editor::client;
using Catch::Approx;

namespace {
    // A 3 x 3 sample map with a border of 1: the middle sample 16 (10 world units high), the rest 0.
    MapScene peak() {
        MapScene mapScene;
        mapScene.width = 3;
        mapScene.height = 3;
        mapScene.border = 1;
        mapScene.heights.assign(9, 0);
        mapScene.heights.at(4) = 16;
        return mapScene;
    }
}

TEST_CASE("the ground's height is bilinear between the samples, like the core's", "[scene]") {
    const auto mapScene = peak();
    CHECK(mapScene.groundHeight(0, 0) == Approx(10));
    CHECK(mapScene.groundHeight(-10, 0) == Approx(0));
    CHECK(mapScene.groundHeight(-5, 0) == Approx(5));
    CHECK(mapScene.groundHeight(-5, -5) == Approx(2.5));
    // Outside the map: the edge's samples.
    CHECK(mapScene.groundHeight(-100, -100) == Approx(0));
    CHECK(MapScene{}.groundHeight(0, 0) == 0);
}

TEST_CASE("the scene's extent and playable area", "[scene]") {
    auto mapScene = peak();
    CHECK(mapScene.extent() == std::array<float, 4>{-10, -10, 10, 10});
    // No playable area stored: the map inside its border.
    CHECK(mapScene.playableOrWhole() == std::array<float, 4>{0, 0, 10, 10});
    mapScene.playable = {0, 0, 5, 7};
    CHECK(mapScene.playableOrWhole() == std::array<float, 4>{0, 0, 5, 7});
    CHECK_FALSE(mapScene.isEmpty());
    CHECK(MapScene{}.isEmpty());
}
