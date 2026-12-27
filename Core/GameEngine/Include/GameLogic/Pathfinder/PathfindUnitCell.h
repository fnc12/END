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

#include "Lib/BaseType.h"
#include "Common/GameType.h"

class Xfer;

// One pathfinder cell that units hold, as a save keeps it (Pathfinder::xfer version 3): the unit that has its goal
// there, the unit standing there and the aircraft that has its goal there. The pathfinder keeps these marks as the
// units move (Pathfinder::updateGoal, updatePos); when two units mark the same cell, the later one wins, so the marks
// cannot be worked out again from the units after a load.
struct PathfindUnitCell {
    PathfindLayerEnum layer = LAYER_GROUND;
    Int cellX = 0;
    Int cellY = 0;
    ObjectID goalUnitID = INVALID_ID;
    ObjectID positionUnitID = INVALID_ID;
    ObjectID goalAircraftID = INVALID_ID;

    /// The cell's fields in this order: layer, cell x, cell y, goal unit, position unit, goal aircraft.
    void xfer(Xfer& xfer);

    bool operator==(const PathfindUnitCell& other) const = default;
};
