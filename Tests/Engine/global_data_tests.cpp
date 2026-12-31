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

// GlobalData (Common/GlobalData.h): its overrides (a map.ini's GameData block, newOverride) and their removal when the
// game ends (reset, called on the original instance by the subsystem list). One test case per function tested, a
// section per branch.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "GlobalDataOwner.h"

#include "Common/GlobalData.h"
#include "GameLogic/Weapon.h"

TEST_CASE("GlobalData", "[constructor]") {
    GlobalDataOwner globalDataOwner;
    GlobalData& globalData = globalDataOwner.globalData();

    CHECK_FALSE(globalData.m_commandLineData.lanNamesCheck);
    CHECK(globalData.m_commandLineData.shellClicks.empty());
}

TEST_CASE("GlobalData", "[reset]") {
    GlobalDataOwner globalDataOwner;
    GlobalData& originalGlobalData = globalDataOwner.globalData();

    SECTION("no override: the original stays") {
        originalGlobalData.reset();

        CHECK(TheWritableGlobalData == &originalGlobalData);
    }
    SECTION("one override (a map's GameData), reset through the original as the subsystem list does: the original "
            "again, with its own values") {
        TheWritableGlobalData->newOverride();
        TheWritableGlobalData->cashBountyTextForReceiverOnly = true;
        REQUIRE(TheWritableGlobalData != &originalGlobalData);

        originalGlobalData.reset();

        CHECK(TheWritableGlobalData == &originalGlobalData);
        CHECK_FALSE(TheWritableGlobalData->cashBountyTextForReceiverOnly);
    }
    SECTION("two overrides: both removed") {
        TheWritableGlobalData->newOverride();
        TheWritableGlobalData->newOverride();
        TheWritableGlobalData->cashBountyTextForReceiverOnly = true;

        originalGlobalData.reset();

        CHECK(TheWritableGlobalData == &originalGlobalData);
        CHECK_FALSE(TheWritableGlobalData->cashBountyTextForReceiverOnly);
    }
    SECTION("reset through the latest override: the original again") {
        TheWritableGlobalData->newOverride();

        TheWritableGlobalData->reset();

        CHECK(TheWritableGlobalData == &originalGlobalData);
    }
}

TEST_CASE("GlobalData", "[newOverride]") {
    GlobalDataOwner globalDataOwner;
    GlobalData& originalGlobalData = globalDataOwner.globalData();
    originalGlobalData.cashBountyTextForReceiverOnly = true;

    SECTION("a copy of the latest data, the latest itself; the original keeps its values") {
        GlobalData* overrideGlobalData = TheWritableGlobalData->newOverride();
        overrideGlobalData->m_checkForUpdates = !originalGlobalData.m_checkForUpdates;

        CHECK(overrideGlobalData == TheWritableGlobalData);
        CHECK(overrideGlobalData != &originalGlobalData);
        CHECK(overrideGlobalData->cashBountyTextForReceiverOnly);
        CHECK(overrideGlobalData->m_checkForUpdates != originalGlobalData.m_checkForUpdates);

        originalGlobalData.reset();
    }
    SECTION("the command line's data goes along: -lanNamesCheck still asked for (GameMain reads it from the latest)") {
        originalGlobalData.m_commandLineData.lanNamesCheck = true;

        GlobalData* overrideGlobalData = TheWritableGlobalData->newOverride();

        CHECK(overrideGlobalData->m_commandLineData.lanNamesCheck);

        originalGlobalData.reset();
    }
    SECTION("the command line's data goes along: -shellClicks still there (Shell::init reads it from the latest)") {
        originalGlobalData.m_commandLineData.shellClicks = "ButtonSinglePlayer,1;@quit,2";

        GlobalData* overrideGlobalData = TheWritableGlobalData->newOverride();

        CHECK(overrideGlobalData->m_commandLineData.shellClicks == "ButtonSinglePlayer,1;@quit,2");

        originalGlobalData.reset();
    }
    SECTION("a weapon bonus set of its own, so the original's outlives the override") {
        WeaponBonusSet* originalWeaponBonusSet = originalGlobalData.m_weaponBonusSet;
        GlobalData* overrideGlobalData = TheWritableGlobalData->newOverride();

        CHECK(overrideGlobalData->m_weaponBonusSet != nullptr);
        CHECK(overrideGlobalData->m_weaponBonusSet != originalWeaponBonusSet);
        CHECK(originalGlobalData.m_weaponBonusSet == originalWeaponBonusSet);

        originalGlobalData.reset();
    }
}
