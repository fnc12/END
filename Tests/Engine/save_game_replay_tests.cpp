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

// SaveGameReplay (Common/SaveGameReplay.h): the save game block of the match's replay written and read back. That a
// game loaded from a save is recorded on from it is the replay runners' (Tests/replays/save-start-replays.json).
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/SaveGameReplay.h"
#include "Common/XferLoad.h"
#include "Common/XferSave.h"
#include "TemporaryFile.h"

#include <optional>
#include <string>

namespace {
    // A replay of a match that started on 30.12.2026 at 21:05:33.250 on Corridors.
    MatchReplay corridorsReplay() {
        MatchReplay matchReplay;
        matchReplay.bytes = std::string("GENREP\0\x01\x02 commands", 18);
        matchReplay.startTime.wYear = 2026;
        matchReplay.startTime.wMonth = 12;
        matchReplay.startTime.wDayOfWeek = 3;
        matchReplay.startTime.wDay = 30;
        matchReplay.startTime.wHour = 21;
        matchReplay.startTime.wMinute = 5;
        matchReplay.startTime.wSecond = 33;
        matchReplay.startTime.wMilliseconds = 250;
        matchReplay.mapPath = "userdata\\maps\\corridors\\corridors.endmap";
        return matchReplay;
    }

    // The block saved by savedReplay and loaded into loadedReplay.
    void saveAndLoad(SaveGameReplay& savedReplay, SaveGameReplay& loadedReplay) {
        const TemporaryFile saveFile("save_game_replay.sav");
        XferSave xferSave;
        xferSave.open(saveFile.path().c_str());
        savedReplay.xfer(&xferSave);
        xferSave.close();
        XferLoad xferLoad;
        xferLoad.open(saveFile.path().c_str());
        loadedReplay.xfer(&xferLoad);
        xferLoad.close();
    }
}

TEST_CASE("SaveGameReplay", "[xfer]") {
    SaveGameReplay savedReplay;
    SaveGameReplay loadedReplay;
    SECTION("a save of a recorded match holds its replay, its start and its map") {
        savedReplay.setMatchReplay(corridorsReplay());

        saveAndLoad(savedReplay, loadedReplay);

        const MatchReplay expectedReplay = corridorsReplay();
        REQUIRE(loadedReplay.getMatchReplay().has_value());
        const MatchReplay& matchReplay = loadedReplay.getMatchReplay().value();
        CHECK(matchReplay.bytes == expectedReplay.bytes);
        CHECK(matchReplay.startTime.wYear == 2026);
        CHECK(matchReplay.startTime.wMonth == 12);
        CHECK(matchReplay.startTime.wDayOfWeek == 3);
        CHECK(matchReplay.startTime.wDay == 30);
        CHECK(matchReplay.startTime.wHour == 21);
        CHECK(matchReplay.startTime.wMinute == 5);
        CHECK(matchReplay.startTime.wSecond == 33);
        CHECK(matchReplay.startTime.wMilliseconds == 250);
        CHECK(matchReplay.mapPath == expectedReplay.mapPath);
    }
    SECTION("a save of a game that is not recorded holds none, and the load drops what an earlier load read") {
        loadedReplay.setMatchReplay(corridorsReplay());

        saveAndLoad(savedReplay, loadedReplay);

        CHECK_FALSE(loadedReplay.getMatchReplay().has_value());
    }
    SECTION("a replay with no bytes and no map stays a replay") {
        savedReplay.setMatchReplay(MatchReplay{});

        saveAndLoad(savedReplay, loadedReplay);

        REQUIRE(loadedReplay.getMatchReplay().has_value());
        CHECK(loadedReplay.getMatchReplay()->bytes.empty());
        CHECK(loadedReplay.getMatchReplay()->mapPath.empty());
    }
}

TEST_CASE("SaveGameReplay", "[setMatchReplay]") {
    SaveGameReplay saveGameReplay;
    CHECK_FALSE(saveGameReplay.getMatchReplay().has_value());

    saveGameReplay.setMatchReplay(corridorsReplay());
    REQUIRE(saveGameReplay.getMatchReplay().has_value());
    CHECK(saveGameReplay.getMatchReplay()->mapPath == corridorsReplay().mapPath);

    saveGameReplay.setMatchReplay(std::nullopt);
    CHECK_FALSE(saveGameReplay.getMatchReplay().has_value());
}
