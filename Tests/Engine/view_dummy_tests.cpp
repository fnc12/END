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

// ViewDummy (GameClient/View.h): the headless game's view. It draws nothing; its position is the point it looks at, as
// a W3DView's.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "GameClient/View.h"

TEST_CASE("ViewDummy", "[lookAt]") {
    ViewDummy viewDummy;
    viewDummy.setWidth(800);
    viewDummy.setHeight(600);
    Coord3D point;
    point.x = 2700.0f;
    point.y = 1020.0f;
    point.z = 10.0f;

    SECTION("a point: the view's position is that point, not the corner of a rectangle around it") {
        viewDummy.lookAt(&point);

        CHECK(viewDummy.getPosition().x == 2700.0f);
        CHECK(viewDummy.getPosition().y == 1020.0f);
    }
    SECTION("no point: the position unchanged") {
        viewDummy.lookAt(&point);
        viewDummy.lookAt(nullptr);

        CHECK(viewDummy.getPosition().x == 2700.0f);
        CHECK(viewDummy.getPosition().y == 1020.0f);
    }
    SECTION("a trigger's or a script's camera move: at once at the point") {
        viewDummy.moveCameraTo(&point, 1000, 0, true, 250.0f, 250.0f);

        CHECK(viewDummy.getPosition().x == 2700.0f);
        CHECK(viewDummy.getPosition().y == 1020.0f);
    }
}
