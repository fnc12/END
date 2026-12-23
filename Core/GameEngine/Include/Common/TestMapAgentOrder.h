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


// One order of -testMapAgent's player (Common/TestMapAgentChannel.h): what a click on the screen would order the named
// objects to do. Standalone (no engine types): Tests/Catch2/test_map_agent_order_parser_tests.cpp.

#pragma once

#include <cstdint>
#include <vector>

struct TestMapAgentOrder {
    enum class Kind : std::uint8_t {
        move,  // a right click on the ground: MSG_DO_MOVETO
        attackMove,  // the attack-move click: MSG_DO_ATTACKMOVETO
        attack,  // a right click on an enemy: MSG_DO_ATTACK_OBJECT
        stop,  // the Stop button: MSG_DO_STOP
    };

    Kind kind = Kind::stop;
    std::vector<std::uint32_t> objectIds;  // the objects the order selects
    float x = 0.0f;  // move, attackMove: the point clicked (world units)
    float y = 0.0f;
    std::uint32_t targetId = 0;  // attack: the object clicked

    bool operator==(const TestMapAgentOrder& other) const;
    bool operator!=(const TestMapAgentOrder& other) const;
};
