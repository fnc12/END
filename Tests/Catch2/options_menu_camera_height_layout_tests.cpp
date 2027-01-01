/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "GameClient/OptionsMenuCameraHeightLayout.h"

namespace {
    // OptionsMenu.wnd's scroll speed rows in ScrollParent (151, 272): the label (160, 348)-(624, 372), the slider
    // (167, 373)-(611, 397), at a scale.
    WindowRectangle scaledRow(int left, int top, int right, int bottom, double scale) {
        WindowRectangle row;
        row.x = static_cast<int>((left - 151) * scale);
        row.y = static_cast<int>((top - 272) * scale);
        row.width = static_cast<int>((right - left) * scale);
        row.height = static_cast<int>((bottom - top) * scale);
        return row;
    }
}

TEST_CASE("OptionsMenuCameraHeightLayout", "[scrollSpeedLabelName]") {
    CHECK(OptionsMenuCameraHeightLayout().scrollSpeedLabelName() == "OptionsMenu.wnd:ScrollSpeedLabel");
}

TEST_CASE("OptionsMenuCameraHeightLayout", "[scrollSpeedSliderName]") {
    CHECK(OptionsMenuCameraHeightLayout().scrollSpeedSliderName() == "OptionsMenu.wnd:SliderScrollSpeed");
}

TEST_CASE("OptionsMenuCameraHeightLayout", "[cameraHeightLabelName]") {
    CHECK(OptionsMenuCameraHeightLayout().cameraHeightLabelName() == "OptionsMenu.wnd:CameraHeightLabel");
}

TEST_CASE("OptionsMenuCameraHeightLayout", "[cameraHeightSliderName]") {
    CHECK(OptionsMenuCameraHeightLayout().cameraHeightSliderName() == "OptionsMenu.wnd:SliderCameraHeight");
}

TEST_CASE("OptionsMenuCameraHeightLayout", "[leftPart]") {
    const OptionsMenuCameraHeightLayout layout;
    const double scale = GENERATE(1.0, 1.28, 1.8, 2.4);
    CAPTURE(scale);
    const WindowRectangle row = scaledRow(167, 373, 611, 397, scale);
    const WindowRectangle part = layout.leftPart(row);
    // Where the row starts, as tall, less than half of it.
    CHECK(part.x == row.x);
    CHECK(part.y == row.y);
    CHECK(part.height == row.height);
    CHECK(part.width * 2 < row.width);
    CHECK(part.width * 2 >= row.width - row.width / 20 - 1);
}

TEST_CASE("OptionsMenuCameraHeightLayout", "[rightPart]") {
    const OptionsMenuCameraHeightLayout layout;
    const double scale = GENERATE(1.0, 1.28, 1.8, 2.4);
    CAPTURE(scale);
    const WindowRectangle row = scaledRow(160, 348, 624, 372, scale);
    const WindowRectangle left = layout.leftPart(row);
    const WindowRectangle right = layout.rightPart(row);
    // As wide as the left part, right-aligned with the row, a gap between them.
    CHECK(right.width == left.width);
    CHECK(right.x + right.width == row.x + row.width);
    CHECK(right.y == row.y);
    CHECK(right.height == row.height);
    CHECK(right.x >= left.x + left.width + row.width / 20);
}

TEST_CASE("OptionsMenuCameraHeightLayout: at 800x600 the camera slider fills the right half of EA's scroll row") {
    const OptionsMenuCameraHeightLayout layout;
    const WindowRectangle row = scaledRow(167, 373, 611, 397, 1.0);
    // 444 wide: a 22 gap, 211 each.
    CHECK(layout.leftPart(row).width == 211);
    CHECK(layout.rightPart(row).x == 16 + 444 - 211);
}
