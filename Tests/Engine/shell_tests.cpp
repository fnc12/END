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

// Shell (GameClient/Shell.h): it parses -shellClicks once, when it is made, not in init, which runs again on every
// resolution change (recreateWindowLayouts) while a step of those clicks is being performed.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "GlobalDataOwner.h"
#include "StandardErrorCapture.h"

#include "Common/GlobalData.h"
#include "GameClient/Shell.h"

TEST_CASE("Shell", "[constructor]") {
    GlobalDataOwner globalDataOwner;
    GlobalData& globalData = globalDataOwner.globalData();
    StandardErrorCapture standardErrorCapture;

    SECTION("no -shellClicks: nothing printed") {
        Shell shell;

        CHECK(standardErrorCapture.text().empty());
    }
    SECTION("well-formed -shellClicks: no error") {
        globalData.m_commandLineData.shellClicks = "ButtonSinglePlayer,1;@quit,2";

        Shell shell;

        CHECK(standardErrorCapture.text().empty());
    }
    SECTION("malformed -shellClicks: the error once, when the shell is made") {
        globalData.m_commandLineData.shellClicks = "ButtonSinglePlayer,soon";

        Shell shell;

        CHECK(standardErrorCapture.text() ==
              "SHELL_CLICK error: -shellClicks 'ButtonSinglePlayer,soon' is not \"<window>,<seconds>;...\"\n");
    }
}
