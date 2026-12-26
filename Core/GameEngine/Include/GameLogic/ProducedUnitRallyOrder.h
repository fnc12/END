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

#include "Common/GameType.h"
#include "GameLogic/ProducedUnitRallyOrderType.h"

// The order a unit leaving its factory gets from the factory's rally point (RallyPointTargetRule::orderFor): move to
// the position (as every rally point did before), enter the target building (a container) or attack it (an enemy's).
struct ProducedUnitRallyOrder {
    ProducedUnitRallyOrderType type = ProducedUnitRallyOrderType::moveToPosition;
    // Where it goes: the target building's position, or the rally point when the building is gone.
    Coord3D position = {0.0f, 0.0f, 0.0f};
    // The building it enters or attacks (INVALID_ID when it only moves).
    ObjectID targetID = INVALID_ID;
};
