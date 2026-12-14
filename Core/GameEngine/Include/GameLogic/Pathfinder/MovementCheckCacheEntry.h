/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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
#include "GameLogic/Pathfinder/TCheckMovementInfo.h"

/// One cell's answer of Pathfinder::checkForMovement in the current search: what was asked (the object, the
/// obstacle it ignores and the input part of movementInfo) and what was found (canMove and the output part).
struct MovementCheckCacheEntry
{
	UnsignedInt generation = 0;

	ObjectID objectID = INVALID_ID;

	ObjectID ignoredObstacleID = INVALID_ID;

	TCheckMovementInfo movementInfo = {};

	Bool canMove = false;
};
