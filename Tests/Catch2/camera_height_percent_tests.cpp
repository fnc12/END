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

#include <cmath>
#include <string>

#include "GameClient/CameraHeightPercent.h"

TEST_CASE("CameraHeightPercent", "[minimum]") {
    CHECK(CameraHeightPercent().minimum() == 100);
}

TEST_CASE("CameraHeightPercent", "[maximum]") {
    CHECK(CameraHeightPercent().maximum() == 500);
}

TEST_CASE("CameraHeightPercent", "[standard]") {
    // EA's camera, the lowest setting.
    const CameraHeightPercent cameraHeightPercent;
    CHECK(cameraHeightPercent.standard() == 100);
    CHECK(cameraHeightPercent.standard() == cameraHeightPercent.minimum());
}

TEST_CASE("CameraHeightPercent", "[optionsKey]") {
    CHECK(CameraHeightPercent().optionsKey() == "CameraHeightPercent");
}

TEST_CASE("CameraHeightPercent", "[oldOptionsKey]") {
    CHECK(CameraHeightPercent().oldOptionsKey() == "MaxCameraHeight");
}

TEST_CASE("CameraHeightPercent", "[clamped]") {
    const CameraHeightPercent cameraHeightPercent;
    CHECK(cameraHeightPercent.clamped(250) == 250);
    CHECK(cameraHeightPercent.clamped(0) == 100);
    CHECK(cameraHeightPercent.clamped(-5) == 100);
    CHECK(cameraHeightPercent.clamped(501) == 500);
}

TEST_CASE("CameraHeightPercent", "[parsed]") {
    const CameraHeightPercent cameraHeightPercent;

    SECTION("a number, within the range") {
        CHECK(cameraHeightPercent.parsed("250") == 250);
        CHECK(cameraHeightPercent.parsed(" 300") == 300);
        CHECK(cameraHeightPercent.parsed("9000") == 500);
        CHECK(cameraHeightPercent.parsed("50") == 100);
    }

    SECTION("no number: EA's camera") {
        const std::string text = GENERATE(std::string(), std::string("high"), std::string(" "));
        CAPTURE(text);
        CHECK(cameraHeightPercent.parsed(text) == 100);
    }
}

TEST_CASE("CameraHeightPercent", "[fromOldMaxCameraHeight]") {
    const CameraHeightPercent cameraHeightPercent;

    SECTION("GeneralsX's height over EA's") {
        // The GeneralsX window's default was 500, EA's GameData.ini has 310.
        CHECK(cameraHeightPercent.fromOldMaxCameraHeight(500.0f, 310.0f) == 161);
        CHECK(cameraHeightPercent.fromOldMaxCameraHeight(620.0f, 310.0f) == 200);
        CHECK(cameraHeightPercent.fromOldMaxCameraHeight(310.0f, 310.0f) == 100);
    }

    SECTION("within the range") {
        CHECK(cameraHeightPercent.fromOldMaxCameraHeight(100.0f, 310.0f) == 100);
        CHECK(cameraHeightPercent.fromOldMaxCameraHeight(1000.0f, 150.0f) == 500);
        CHECK(cameraHeightPercent.fromOldMaxCameraHeight(1.0e30f, 310.0f) == 500);
    }

    SECTION("no usable heights: EA's camera") {
        CHECK(cameraHeightPercent.fromOldMaxCameraHeight(NAN, 310.0f) == 100);
        CHECK(cameraHeightPercent.fromOldMaxCameraHeight(INFINITY, 310.0f) == 100);
        CHECK(cameraHeightPercent.fromOldMaxCameraHeight(500.0f, 0.0f) == 100);
        CHECK(cameraHeightPercent.fromOldMaxCameraHeight(500.0f, NAN) == 100);
    }
}

TEST_CASE("CameraHeightPercent", "[heightScale]") {
    const CameraHeightPercent cameraHeightPercent;
    CHECK(cameraHeightPercent.heightScale(100) == 1.0f);
    CHECK(cameraHeightPercent.heightScale(250) == 2.5f);
    CHECK(cameraHeightPercent.heightScale(500) == 5.0f);
    CHECK(cameraHeightPercent.heightScale(1000) == 5.0f);
    CHECK(cameraHeightPercent.heightScale(10) == 1.0f);
}
