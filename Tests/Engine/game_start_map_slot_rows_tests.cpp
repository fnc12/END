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

// GameStartMapSlotRows: one test case per function, a section per branch. A new game starts with the lobby's map's
// slot rules; a save game's load with the rules of the map the save carries (the opened map), even when the
// installed map of that name has other rules or none (it is missing or another version).
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "GameNetwork/GameStartMapSlotRows.h"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {
    using end_map::MapContent;
    using end_map::MapSlotRow;

    MapSlotRow slotRow(std::int64_t position, std::string_view teams) {
        MapSlotRow row;
        row.position = position;
        row.teams = std::string(teams);
        return row;
    }

    std::vector<MapSlotRow> rowsOf(std::span<const MapSlotRow> rows) {
        return std::vector<MapSlotRow>(rows.begin(), rows.end());
    }
}

TEST_CASE("GameStartMapSlotRows", "[find]") {
    const GameStartMapSlotRows gameStartMapSlotRows;
    const std::vector<MapSlotRow> lobbyRows = {slotRow(0, "1;2"), slotRow(1, "1")};
    MapContent savedMapContent;
    savedMapContent.mapSlots = {slotRow(0, "2"), slotRow(1, "2"), slotRow(2, "1")};

    SECTION("a new game: the lobby's map's rules, also with a map open") {
        CHECK(rowsOf(gameStartMapSlotRows.find(false, &savedMapContent, lobbyRows)) == lobbyRows);
        CHECK(rowsOf(gameStartMapSlotRows.find(false, nullptr, lobbyRows)) == lobbyRows);
    }
    SECTION("a save game's load: the rules of the map the save carries, not the installed map's") {
        CHECK(rowsOf(gameStartMapSlotRows.find(true, &savedMapContent, lobbyRows)) == savedMapContent.mapSlots);
    }
    SECTION("a save game's load when the installed map is missing (no lobby rules): still the save's map's rules") {
        CHECK(rowsOf(gameStartMapSlotRows.find(true, &savedMapContent, {})) == savedMapContent.mapSlots);
    }
    SECTION("a save game's load of a map without rules: none, whatever the installed map of that name has") {
        const MapContent mapContentWithoutRules;
        CHECK(gameStartMapSlotRows.find(true, &mapContentWithoutRules, lobbyRows).empty());
    }
    SECTION("a save game's load with no map open: the lobby's map's rules") {
        CHECK(rowsOf(gameStartMapSlotRows.find(true, nullptr, lobbyRows)) == lobbyRows);
    }
}
