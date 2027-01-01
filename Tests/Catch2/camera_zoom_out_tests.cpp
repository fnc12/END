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
#include <limits>

#include "GameClient/CameraZoomOut.h"

namespace {
    // A view like EA's at its default pitch, one unit above the ground: the far side of the screen sees much further
    // than the near one, and is wider.
    GroundRectangle eaLikeFootprint() {
        GroundRectangle footprint;
        footprint.left = -2.0f;
        footprint.right = 2.0f;
        footprint.bottom = -0.5f;
        footprint.top = 3.0f;
        return footprint;
    }

    // The playable area from (0, 0) and the border of the whole map around it.
    GroundRectangle playableArea(float width, float height) {
        GroundRectangle area;
        area.right = width;
        area.top = height;
        return area;
    }

    GroundRectangle mapArea(float width, float height, float border) {
        GroundRectangle area;
        area.left = -border;
        area.bottom = -border;
        area.right = width + border;
        area.top = height + border;
        return area;
    }
}

TEST_CASE("CameraZoomOut", "[mapHeightLimit]") {
    const CameraZoomOut cameraZoomOut;

    SECTION("the far side of the view reaches the map's edge first") {
        // Middle (1000, 1000), 300 of border: the top has 1300 of room and moves 3 per unit, the sides 1300 and 2; 15% of
        // margin below that.
        const float limit = cameraZoomOut.mapHeightLimit(eaLikeFootprint(),
                                                         playableArea(2000.0f, 2000.0f),
                                                         mapArea(2000.0f, 2000.0f, 300.0f));
        CHECK(limit == 1300.0f / 3.0f * 0.85f);
    }

    SECTION("a bigger map lets the camera higher") {
        const float smallMapLimit = cameraZoomOut.mapHeightLimit(eaLikeFootprint(),
                                                                 playableArea(2000.0f, 2000.0f),
                                                                 mapArea(2000.0f, 2000.0f, 300.0f));
        const float bigMapLimit = cameraZoomOut.mapHeightLimit(eaLikeFootprint(),
                                                               playableArea(6000.0f, 6000.0f),
                                                               mapArea(6000.0f, 6000.0f, 300.0f));
        CHECK(bigMapLimit == 3300.0f / 3.0f * 0.85f);
        CHECK(bigMapLimit > smallMapLimit);
    }

    SECTION("a wide map is limited by its height, a tall one by its width") {
        const float wideMapLimit = cameraZoomOut.mapHeightLimit(eaLikeFootprint(),
                                                                playableArea(8000.0f, 1000.0f),
                                                                mapArea(8000.0f, 1000.0f, 0.0f));
        CHECK(wideMapLimit == 500.0f / 3.0f * 0.85f);
        const float tallMapLimit = cameraZoomOut.mapHeightLimit(eaLikeFootprint(),
                                                                playableArea(1000.0f, 8000.0f),
                                                                mapArea(1000.0f, 8000.0f, 0.0f));
        CHECK(tallMapLimit == 500.0f / 2.0f * 0.85f);
    }

    SECTION("each side of the view against its own side of the map") {
        // Only the left side of the view moves out (to the left), and the map has 100 of room there.
        GroundRectangle footprint;
        footprint.left = -4.0f;
        GroundRectangle map = mapArea(1000.0f, 1000.0f, 0.0f);
        map.left = 400.0f;
        CHECK(cameraZoomOut.mapHeightLimit(footprint, playableArea(1000.0f, 1000.0f), map) == 100.0f / 4.0f * 0.85f);
        // Only the near side, with 200 of room below the middle.
        GroundRectangle nearFootprint;
        nearFootprint.bottom = -2.0f;
        GroundRectangle nearMap = mapArea(1000.0f, 1000.0f, 0.0f);
        nearMap.bottom = 300.0f;
        CHECK(cameraZoomOut.mapHeightLimit(nearFootprint, playableArea(1000.0f, 1000.0f), nearMap) ==
              200.0f / 2.0f * 0.85f);
    }

    SECTION("no side of the view moves out: no limit") {
        const GroundRectangle pointFootprint;
        const float limit = cameraZoomOut.mapHeightLimit(pointFootprint,
                                                         playableArea(1000.0f, 1000.0f),
                                                         mapArea(1000.0f, 1000.0f, 0.0f));
        CHECK(std::isinf(limit));
    }

    SECTION("a middle outside the map: no room, no height") {
        GroundRectangle map = mapArea(1000.0f, 1000.0f, 0.0f);
        map.right = 100.0f;
        CHECK(cameraZoomOut.mapHeightLimit(eaLikeFootprint(), playableArea(1000.0f, 1000.0f), map) == 0.0f);
    }
}

TEST_CASE("CameraZoomOut", "[playerMaxHeight]") {
    const CameraZoomOut cameraZoomOut;
    const float infinity = std::numeric_limits<float>::infinity();

    SECTION("the player's scale where the map allows it") {
        CHECK(cameraZoomOut.playerMaxHeight(310.0f, 5.0f, infinity) == 1550.0f);
        CHECK(cameraZoomOut.playerMaxHeight(310.0f, 2.0f, 1000.0f) == 620.0f);
    }

    SECTION("no higher than the map's limit") {
        CHECK(cameraZoomOut.playerMaxHeight(310.0f, 5.0f, 800.0f) == 800.0f);
    }

    SECTION("never lower than EA's height") {
        // EA's scale, or a map so small that even EA's camera sees past its edge.
        const float mapHeightLimit = GENERATE(0.0f, 100.0f, 309.0f, 1000.0f);
        CAPTURE(mapHeightLimit);
        CHECK(cameraZoomOut.playerMaxHeight(310.0f, 1.0f, mapHeightLimit) == 310.0f);
        CHECK(cameraZoomOut.playerMaxHeight(310.0f, 0.5f, mapHeightLimit) == 310.0f);
        CHECK(cameraZoomOut.playerMaxHeight(310.0f, 5.0f, mapHeightLimit) >= 310.0f);
    }
}

TEST_CASE("CameraZoomOut", "[scrollSpeedFactor]") {
    const CameraZoomOut cameraZoomOut;

    SECTION("as EA up to EA's height") {
        const float height = GENERATE(0.0f, 120.0f, 232.0f, 310.0f);
        CAPTURE(height);
        CHECK(cameraZoomOut.scrollSpeedFactor(height, 310.0f) == 1.0f);
    }

    SECTION("higher: as much faster as the camera is higher") {
        CHECK(cameraZoomOut.scrollSpeedFactor(620.0f, 310.0f) == 2.0f);
        CHECK(cameraZoomOut.scrollSpeedFactor(1550.0f, 310.0f) == 5.0f);
    }

    SECTION("no EA height yet: as EA") {
        CHECK(cameraZoomOut.scrollSpeedFactor(620.0f, 0.0f) == 1.0f);
    }
}
