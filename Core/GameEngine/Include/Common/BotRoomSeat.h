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

// GeneralsX @feature fnc12 13/12/2026 One seat of a room an END bot hosts, as its title counts it (Common/BotRoomName.h):
// a person, an open slot a person can take, or a computer player; the host itself and observers are no
// seats. Standalone (no engine types): Tests/Catch2/bot_room_name_tests.cpp.

#pragma once

#include <string>

struct BotRoomSeat {
    enum class Kind {
        person,
        computer,
        openSlot,  // a person's seat nobody took yet: no team of its own (the host sets the joiner's team)
    };

    Kind kind = Kind::person;
    std::string difficulty;  // a computer's: "easy", "medium" or "hard"
    int team = -1;  // 0-based; -1: no team (the seat plays for itself)
};
