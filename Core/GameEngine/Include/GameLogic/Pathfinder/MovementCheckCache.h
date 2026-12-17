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
#include "GameLogic/Pathfinder/MovementCheckCacheEntry.h"
#include "GameLogic/Pathfinder/TCheckMovementInfo.h"

#include <vector>

// GeneralsX @performance fnc12 14/12/2026 The answers of Pathfinder::checkForMovement during one path search.
// A search asks about the same cell many times: every cell it takes off the open list walks a straight line to the
// goal (examineCellsCallback), and those lines run over the same cells again and again. On "Straight to Hormuz" a
// battleship's search asked 1.27 million times about 20 thousand cells (98 % repeats) and took half a second.
// Nothing a check reads (the cells' units, relationships, what can be crushed) changes during one search, so a
// repeated question gets the first answer: the same answer the check would compute, on every platform, so paths
// and CRCs stay exactly as they were. Every search starts with beginSearch and ends with endSearch, so an answer
// never outlives the search that computed it.
class MovementCheckCache {
  public:
    /// Forgets everything and frees the memory (a new map).
    void reset();

    /// A new search on a map of this extent: earlier answers are forgotten.
    void beginSearch(const IRegion2D& extent);

    /// The search is over: its answers are forgotten.
    void endSearch();

    /// True and the answer (canMove and the output part of movementInfo) if this question was answered in this search.
    Bool lookUp(ObjectID objectID, ObjectID ignoredObstacleID, TCheckMovementInfo& movementInfo, Bool& canMove) const;

    /// Keeps the answer to this question for the rest of the search.
    void remember(ObjectID objectID, ObjectID ignoredObstacleID, const TCheckMovementInfo& movementInfo, Bool canMove);

  private:
    /// The index of the cell's entry, or -1 if the cell is outside the extent.
    Int entryIndex(const ICoord2D& cell) const;

    void forgetAll();

    std::vector<MovementCheckCacheEntry> entries;

    IRegion2D extent = {};

    UnsignedInt generation = 0;
};
