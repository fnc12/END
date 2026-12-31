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

// ReplayMapAvailability (Common/ReplayMapAvailability.h): whether the Load Replay menu offers a replay as far as its
// map goes. That a replay carrying its map plays without the map on the device is the replay runners'
// (Tests/replays/save-start-replays.json, "<name>.nomap.rep").
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/ReplayMapAvailability.h"
#include "GameClient/MapUtil.h"

TEST_CASE("ReplayMapAvailability", "[hasMap]") {
    const ReplayMapAvailability replayMapAvailability;
    RecorderClass::ReplayHeader header;
    header.replayStart = ReplayStart::NewGame;
    header.carriesMap = false;
    const MapMetaData mapOnDevice{};
    SECTION("a replay of a new game has its map when the map is on the device") {
        CHECK(replayMapAvailability.hasMap(header, &mapOnDevice));
    }
    SECTION("a replay of a new game whose map is not on the device has none (the map was not found)") {
        CHECK_FALSE(replayMapAvailability.hasMap(header, nullptr));
    }
    SECTION("a replay that carries its map has it, also when the map is not on the device") {
        header.carriesMap = true;
        CHECK(replayMapAvailability.hasMap(header, nullptr));
        CHECK(replayMapAvailability.hasMap(header, &mapOnDevice));
    }
    SECTION("a replay that starts from a save has its map in the save") {
        header.replayStart = ReplayStart::SaveGame;
        CHECK(replayMapAvailability.hasMap(header, nullptr));
    }
}
