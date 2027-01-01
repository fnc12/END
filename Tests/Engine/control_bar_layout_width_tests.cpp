// Copyright 2026 fnc12. GNU General Public License v3 or later.
// ControlBarLayoutWidth: one test case per function. The control bar is laid out in a rect never wider than 4:3 of
// the display's height, so its 800x600 art is not stretched sideways on a wide display (the owner's playtest of
// 30/12/2026: at 1920x1080 it was 2.4 times wide and 1.8 times high).
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "GameClient/ControlBarLayoutWidth.h"

#include <tuple>

TEST_CASE("ControlBarLayoutWidth", "[width]") {
    const ControlBarLayoutWidth controlBarLayoutWidth;

    SECTION("wider than 4:3: 4:3 of the height, the bar scaled the same both ways") {
        const auto [screensLayoutWidth, screenHeight, expectedWidth] = GENERATE(std::make_tuple(1920, 1080, 1440),
                                                                                std::make_tuple(2560, 1440, 1920),
                                                                                std::make_tuple(1280, 720, 960),
                                                                                std::make_tuple(1680, 1050, 1400),
                                                                                std::make_tuple(1366, 768, 1024),
                                                                                std::make_tuple(3840, 2160, 2880),
                                                                                std::make_tuple(1512, 982, 1309));

        REQUIRE(controlBarLayoutWidth.width(screensLayoutWidth, screenHeight) == expectedWidth);
    }

    SECTION("4:3 or narrower: the screens' width, as before") {
        const auto [screensLayoutWidth, screenHeight] = GENERATE(std::make_tuple(800, 600),
                                                                 std::make_tuple(1024, 768),
                                                                 std::make_tuple(1600, 1200),
                                                                 std::make_tuple(1280, 1024));

        REQUIRE(controlBarLayoutWidth.width(screensLayoutWidth, screenHeight) == screensLayoutWidth);
    }

    SECTION("no display yet: the screens' width") {
        const auto [screensLayoutWidth, screenHeight] =
            GENERATE(std::make_tuple(1920, 0), std::make_tuple(0, 0), std::make_tuple(1920, -1));

        REQUIRE(controlBarLayoutWidth.width(screensLayoutWidth, screenHeight) == screensLayoutWidth);
    }
}
