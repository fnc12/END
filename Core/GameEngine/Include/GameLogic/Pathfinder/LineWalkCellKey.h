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

#include "Lib/BaseType.h"
#include "Common/GameType.h"
#include "GameLogic/LocomotorSurfaceTypeMask.h"

/// What a straight line walk of a search (Pathfinder::examineCellsCallback) checks a cell for: the object, the obstacles
/// it ignores and how it moves. A LineWalkCellCache answers only for the key it was asked with.
struct LineWalkCellKey {
    ObjectID objectID = INVALID_ID;

    /// The obstacle the object's AI ignores (Pathfinder::checkForMovement).
    ObjectID ignoredObstacleID = INVALID_ID;

    /// The obstacle the pathfinder ignores in this search (Pathfinder::validMovementPosition).
    ObjectID pathfinderIgnoredObstacleID = INVALID_ID;

    LocomotorSurfaceTypeMask acceptableSurfaces = 0;

    Int radius = 0;

    Bool centerInCell = false;

    Bool isCrusher = false;

    Bool isHuman = false;

    Bool operator==(const LineWalkCellKey& other) const {
        return this->objectID == other.objectID && this->ignoredObstacleID == other.ignoredObstacleID &&
               this->pathfinderIgnoredObstacleID == other.pathfinderIgnoredObstacleID &&
               this->acceptableSurfaces == other.acceptableSurfaces && this->radius == other.radius &&
               this->centerInCell == other.centerInCell && this->isCrusher == other.isCrusher &&
               this->isHuman == other.isHuman;
    }

    Bool operator!=(const LineWalkCellKey& other) const {
        return !(*this == other);
    }
};
