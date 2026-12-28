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

#include "GameLogic/EndTriggerOrderKind.h"

#include "end_triggers/position.h"

#include <cstdint>

class Waypoint;

// One order of the END triggers waiting to be given (EndTriggerOrders): the object values as the triggers hold them
// (object IDs, 0: no object) and the position as its cell (etg::Position, etg::noPositionValue: no position).
struct EndTriggerOrder {
    EndTriggerOrderKind orderKind = EndTriggerOrderKind::stop;

    // The object that gets the order.
    std::int32_t objectValue = 0;

    // object.attack: the object to attack.
    std::int32_t targetValue = 0;

    // object.move_to, object.attack_move_to: the point to move to.
    std::int32_t positionCell = etg::noPositionValue;

    // object.attack_move_path, object.attack_move_path_ahead: the waypoint the path starts at (nullptr: the map has no waypoint of that name). A
    // waypoint lives as long as the map, longer than an order, which never waits into the next frame.
    const Waypoint* pathWaypoint = nullptr;
};
