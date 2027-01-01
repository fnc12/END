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

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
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
    const float eaMaxHeight = 300.0f;

    SECTION("the view's width against the map's width") {
        // 2600 of map from side to side, the view 4 wide per unit (and 3.5 deep): the reach runs out at 2600 / 4; 15% of
        // margin below that reach, taken from EA's height up.
        const float limit = cameraZoomOut.mapHeightLimit(eaLikeFootprint(),
                                                         eaMaxHeight,
                                                         playableArea(2000.0f, 2000.0f),
                                                         mapArea(2000.0f, 2000.0f, 300.0f));
        CHECK(limit == Catch::Approx(0.85f * 2600.0f / 4.0f + 0.15f * eaMaxHeight));
    }

    SECTION("a bigger map lets the camera higher") {
        const float smallMapLimit = cameraZoomOut.mapHeightLimit(eaLikeFootprint(),
                                                                 eaMaxHeight,
                                                                 playableArea(2000.0f, 2000.0f),
                                                                 mapArea(2000.0f, 2000.0f, 300.0f));
        const float bigMapLimit = cameraZoomOut.mapHeightLimit(eaLikeFootprint(),
                                                               eaMaxHeight,
                                                               playableArea(6000.0f, 6000.0f),
                                                               mapArea(6000.0f, 6000.0f, 300.0f));
        CHECK(bigMapLimit == Catch::Approx(0.85f * 6600.0f / 4.0f + 0.15f * eaMaxHeight));
        CHECK(bigMapLimit > smallMapLimit);
    }

    SECTION("a wide map is limited by its depth, a tall one by its width") {
        const float wideMapLimit = cameraZoomOut.mapHeightLimit(eaLikeFootprint(),
                                                                eaMaxHeight,
                                                                playableArea(8000.0f, 1000.0f),
                                                                mapArea(8000.0f, 1000.0f, 0.0f));
        CHECK(wideMapLimit == Catch::Approx(0.85f * 1000.0f / 3.5f + 0.15f * eaMaxHeight));
        const float tallMapLimit = cameraZoomOut.mapHeightLimit(eaLikeFootprint(),
                                                                eaMaxHeight,
                                                                playableArea(1000.0f, 8000.0f),
                                                                mapArea(1000.0f, 8000.0f, 0.0f));
        CHECK(tallMapLimit == Catch::Approx(0.85f * 1000.0f / 4.0f + 0.15f * eaMaxHeight));
    }

    SECTION("the pivot stays in EA's camera area") {
        // The view sees only ahead; the map's top is far, but EA's area keeps the pivot at most at 500, so the view
        // reaches from there to the map's top: 1500 of room for 3 per unit.
        GroundRectangle aheadFootprint;
        aheadFootprint.top = 3.0f;
        GroundRectangle eaArea = playableArea(1000.0f, 1000.0f);
        eaArea.top = 500.0f;
        const float limit =
            cameraZoomOut.mapHeightLimit(aheadFootprint, eaMaxHeight, eaArea, mapArea(1000.0f, 2000.0f, 0.0f));
        CHECK(limit == Catch::Approx(0.85f * 2000.0f / 3.0f + 0.15f * eaMaxHeight));
        // A map's top closer than that: the room from EA's lowest pivot.
        GroundRectangle lowEaArea = playableArea(1000.0f, 1000.0f);
        lowEaArea.bottom = 400.0f;
        const float lowLimit =
            cameraZoomOut.mapHeightLimit(aheadFootprint, eaMaxHeight, lowEaArea, mapArea(1000.0f, 1000.0f, 0.0f));
        CHECK(lowLimit == Catch::Approx(0.85f * 600.0f / 3.0f + 0.15f * eaMaxHeight));
    }

    SECTION("no side of the view moves out: no limit") {
        const GroundRectangle pointFootprint;
        const float limit = cameraZoomOut.mapHeightLimit(pointFootprint,
                                                         eaMaxHeight,
                                                         playableArea(1000.0f, 1000.0f),
                                                         mapArea(1000.0f, 1000.0f, 0.0f));
        CHECK(std::isinf(limit));
    }
}

TEST_CASE("CameraZoomOut", "[cameraArea]") {
    const CameraZoomOut cameraZoomOut;
    const float eaMaxHeight = 300.0f;

    SECTION("up to EA's height: EA's camera area") {
        GroundRectangle eaArea = playableArea(2000.0f, 2000.0f);
        eaArea.left = 250.0f;
        const float height = GENERATE(0.0f, 150.0f, 300.0f);
        CAPTURE(height);
        const GroundRectangle area =
            cameraZoomOut.cameraArea(eaLikeFootprint(), height, eaMaxHeight, eaArea, mapArea(2000.0f, 2000.0f, 300.0f));
        CHECK(area.left == eaArea.left);
        CHECK(area.right == eaArea.right);
        CHECK(area.bottom == eaArea.bottom);
        CHECK(area.top == eaArea.top);
    }

    SECTION("at every height up to the limit the view from each side and corner of the area stays on the map") {
        // A small map and a big one, EA's area a bit inside the playable area; the view turned so the far side
        // points to each side of the map in turn.
        const float mapSize = GENERATE(2000.0f, 6000.0f);
        const int turns = GENERATE(0, 1, 2, 3);
        CAPTURE(mapSize, turns);
        GroundRectangle footprint = eaLikeFootprint();
        for (int turn = 0; turn < turns; ++turn) {
            footprint = GroundRectangle{-footprint.top, footprint.left, -footprint.bottom, footprint.right};
        }
        GroundRectangle eaArea = playableArea(mapSize, mapSize);
        eaArea.left += 200.0f;
        eaArea.bottom += 200.0f;
        eaArea.right -= 200.0f;
        eaArea.top -= 200.0f;
        const GroundRectangle map = mapArea(mapSize, mapSize, 300.0f);
        const float limit = cameraZoomOut.mapHeightLimit(footprint, eaMaxHeight, eaArea, map);
        REQUIRE(limit > eaMaxHeight);

        for (int step = 1; step <= 20; ++step) {
            const float height = eaMaxHeight + (limit - eaMaxHeight) * static_cast<float>(step) / 20.0f;
            CAPTURE(height);
            const GroundRectangle area = cameraZoomOut.cameraArea(footprint, height, eaMaxHeight, eaArea, map);
            // The area shrinks to a point at the limit, never turns inside out, and stays in EA's area.
            CHECK(area.left <= area.right + 0.01f);
            CHECK(area.bottom <= area.top + 0.01f);
            CHECK(area.left >= eaArea.left);
            CHECK(area.right <= eaArea.right);
            CHECK(area.bottom >= eaArea.bottom);
            CHECK(area.top <= eaArea.top);
            // The view from the area's far sides, margin left out, with the camera at this height.
            const float tolerance = 0.05f;
            CHECK(area.left + footprint.left * height >= map.left - tolerance);
            CHECK(area.right + footprint.right * height <= map.right + tolerance);
            CHECK(area.bottom + footprint.bottom * height >= map.bottom - tolerance);
            CHECK(area.top + footprint.top * height <= map.top + tolerance);
        }

        // At the limit the area is a point along the map's tighter axis.
        const GroundRectangle limitArea = cameraZoomOut.cameraArea(footprint, limit, eaMaxHeight, eaArea, map);
        const float width = limitArea.right - limitArea.left;
        const float depth = limitArea.top - limitArea.bottom;
        CHECK(std::min(width, depth) == Catch::Approx(0.0f).margin(0.5f));
    }

    SECTION("higher: the margin keeps the view off the map's edge") {
        // Halfway from EA's height to the limit the view from the area's top side stops short of the map's top.
        const GroundRectangle map = mapArea(6000.0f, 6000.0f, 300.0f);
        const GroundRectangle eaArea = playableArea(6000.0f, 6000.0f);
        const float limit = cameraZoomOut.mapHeightLimit(eaLikeFootprint(), eaMaxHeight, eaArea, map);
        const float height = (eaMaxHeight + limit) * 0.5f;
        const GroundRectangle area = cameraZoomOut.cameraArea(eaLikeFootprint(), height, eaMaxHeight, eaArea, map);
        CHECK(area.top + eaLikeFootprint().top * height < map.top - 100.0f);
    }

    SECTION("above the limit: one point in EA's area") {
        const GroundRectangle map = mapArea(2000.0f, 2000.0f, 300.0f);
        const GroundRectangle eaArea = playableArea(2000.0f, 2000.0f);
        const GroundRectangle area = cameraZoomOut.cameraArea(eaLikeFootprint(), 5000.0f, eaMaxHeight, eaArea, map);
        CHECK(area.left == area.right);
        CHECK(area.bottom == area.top);
        CHECK(area.left >= eaArea.left);
        CHECK(area.left <= eaArea.right);
        CHECK(area.bottom >= eaArea.bottom);
        CHECK(area.bottom <= eaArea.top);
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
