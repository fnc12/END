// Copyright 2026 fnc12. GNU General Public License v3 or later.
// ComboBoxDropDownButtonSize: one test case per function. The drop down arrow of a combo box keeps the shape it has
// at 800x600 (EA's 21 pixels by a 24 pixel high box) at any resolution, the owner's "squeezed" arrows of 28/12/2026.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "GameClient/ComboBoxDropDownButtonSize.h"

#include <tuple>

TEST_CASE("ComboBoxDropDownButtonSize", "[width]") {
    const ComboBoxDropDownButtonSize comboBoxDropDownButtonSize;

    SECTION("800x600, the layouts' own resolution: EA's 21 pixels") {
        REQUIRE(comboBoxDropDownButtonSize.width(800, 600) == 21);
    }

    SECTION("larger screens: by the smaller of the layout's scales, rounded") {
        const auto [layoutWidth, screenHeight, expectedWidth] = GENERATE(std::make_tuple(1920, 1080, 38),
                                                                         std::make_tuple(2560, 1440, 50),
                                                                         std::make_tuple(1280, 720, 25),
                                                                         std::make_tuple(1024, 768, 27),
                                                                         std::make_tuple(1280, 1024, 34),
                                                                         std::make_tuple(3840, 2160, 76));

        REQUIRE(comboBoxDropDownButtonSize.width(layoutWidth, screenHeight) == expectedWidth);
    }

    SECTION("no display yet: EA's 21 pixels") {
        const auto [layoutWidth, screenHeight] = GENERATE(std::make_tuple(0, 0),
                                                          std::make_tuple(1920, 0),
                                                          std::make_tuple(0, 1080),
                                                          std::make_tuple(-1, 600));

        REQUIRE(comboBoxDropDownButtonSize.width(layoutWidth, screenHeight) == 21);
    }
}
