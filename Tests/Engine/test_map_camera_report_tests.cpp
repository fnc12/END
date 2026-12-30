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

// TestMapCameraReport (Common/TestMapCameraReport.h): -testMapCamera. The view is the headless game's (ViewDummy): the
// point it looks at is the one lookAt gave it.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/TestMapCameraReport.h"
#include "GameClient/View.h"
#include "StandardErrorCapture.h"

TEST_CASE("TestMapCameraReport", "[print]") {
    TestMapCameraReport testMapCameraReport;
    ViewDummy viewDummy;
    Coord3D point;
    point.x = 300.5f;
    point.y = 1020.5f;
    point.z = 10.0f;
    viewDummy.lookAt(&point);
    StandardErrorCapture standardErrorCapture;

    SECTION("no view: nothing") {
        testMapCameraReport.print(1, nullptr);

        CHECK(standardErrorCapture.text().empty());
    }
    SECTION("the first frame: the point the view looks at") {
        testMapCameraReport.print(1, &viewDummy);

        CHECK(standardErrorCapture.text() == "TEST_MAP camera frame=1 x=300.5 y=1020.5\n");
    }
    SECTION("the view did not move: no new line") {
        testMapCameraReport.print(1, &viewDummy);
        testMapCameraReport.print(2, &viewDummy);

        CHECK(standardErrorCapture.text() == "TEST_MAP camera frame=1 x=300.5 y=1020.5\n");
    }
    SECTION("the view moved: a line at the frame of the move") {
        testMapCameraReport.print(1, &viewDummy);
        point.x = 2700.0f;
        viewDummy.lookAt(&point);
        testMapCameraReport.print(2, &viewDummy);

        CHECK(standardErrorCapture.text() ==
              "TEST_MAP camera frame=1 x=300.5 y=1020.5\nTEST_MAP camera frame=2 x=2700.0 y=1020.5\n");
    }
}
