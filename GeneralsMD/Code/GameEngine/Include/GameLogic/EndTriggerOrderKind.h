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

#pragma once

#include <cstdint>

// What an order of the END triggers tells an object's AI (END-SANDWORM-PLAN.md 6.3, END-CORRIDORS C11,
// EndTriggerOrders).
enum class EndTriggerOrderKind : std::uint8_t {
    attack = 0,
    stop = 1,
    moveTo = 2,
    attackMoveTo = 3,
    attackMovePath = 4,
    // object.attack_move_path_ahead: as attackMovePath, on ahead after a fight.
    attackMovePathAhead = 5,
};
