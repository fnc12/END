/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

// GeneralsX @feature fnc12 13/12/2026 -botRoom <mode>-<difficulty>: the rooms of the END bot pool (Common/LanTest.h,
// scripts/server/bot-pool/), each one person against computer players:
//   1v1-<difficulty>   the person against one computer
//   2v2-<difficulty>   the person and a computer ally (team 1) against two computers (team 2)
//   ffa-<difficulty>   the person against three computers, each for itself
// with <difficulty> easy, medium or hard (every computer of the room). The host is a dedicated host (slot 0, an
// observer nobody sees: GameInfo::hasDedicatedHost), the person joins the first open slot (slot 1, after the host and
// before the computers), so the slot settings below put the person on the right team. Standalone (no engine
// types): Tests/Catch2/bot_room_configuration_tests.cpp.

#pragma once

#include <string>
#include <string_view>

class BotRoomConfiguration {
  public:
    enum class Mode {
        oneVersusOne,
        twoVersusTwo,
        freeForAll,
    };

    // FALSE for anything but the names above (case does not matter).
    bool parse(std::string_view name);

    Mode mode() const;
    const std::string& difficulty() const;
    // "1v1-hard": the room's name as the pool and the logs know it.
    std::string name() const;

    // The settings of -lanTest host the room means:
    int humans() const;  // -lanTestPlayers: the host and the person
    std::string computerPlayers() const;  // -lanTestAI: "hard" or "hard;hard;hard"
    std::string slots() const;  // -lanTestSlots: "Observer" (the host), the person's and computers' teams

  private:
    Mode roomMode = Mode::oneVersusOne;
    std::string roomDifficulty = "hard";
};
