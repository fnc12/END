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
#include "GameLogic/Pathfinder/LineWalkCellKey.h"

#include <vector>

// GeneralsX @performance fnc12 14/12/2026 What a search's straight line walks know about the ground cells.
// Every cell a search takes off the open list walks a straight line toward the goal (examineCellsCallback) until a cell
// it may not enter; a search for a goal it cannot reach walks a million cells that way, nearly all of them cells it has
// already seen and leaves as they are. Two things are kept per cell for the rest of the search:
// - whether the walk may enter it (its surface, zone, pinch, the units on it: validMovementPosition, isPassable,
//   checkForMovement), which does not change during one search;
// - for a cell on the open or closed list, its cost so far, written by the walk after it looked at the cell. Only the walk
//   changes the cost of a listed cell (examineNeighboringCells and the other expansions skip listed cells), and it writes
//   the new cost here, so the kept cost is the cell's cost: a step onto a listed cell that costs no more than the step
//   would give is known to change nothing without reading the cell (Pathfinder::walkTowardGoal).
// Same answers as the checks, so paths and CRCs stay as they were. A new key (another object or way of moving) or a new
// search forgets everything.
class LineWalkCellCache {
  public:
    /// Forgets everything and frees the memory (a new map).
    void reset();

    /// A new search on a map of this extent: earlier answers are forgotten.
    void beginSearch(const IRegion2D& extent);

    /// The search is over: its answers are forgotten.
    void endSearch();

    /// The walks that follow check cells for this key: answers for another key are forgotten.
    void useKey(const LineWalkCellKey& key);

    /// True and the verdict if this cell was checked for the key in use in this search.
    Bool lookUp(Int cellX, Int cellY, Bool& mayEnter) const {
        const Int index = this->cellIndex(cellX, cellY);
        if (index < 0) {
            return false;
        }
        const UnsignedInt verdict = this->verdicts[static_cast<size_t>(index)];  // cellIndex checked the bounds
        if ((verdict >> 1) != this->generation) {
            return false;
        }
        mayEnter = (verdict & 1u) != 0;
        return true;
    }

    /// Keeps the verdict for this cell and the key in use for the rest of the search.
    void remember(Int cellX, Int cellY, Bool mayEnter);

    /// Keeps the cost so far of this listed cell, whose verdict is kept and says the walk may enter it.
    void rememberCost(Int cellX, Int cellY, UnsignedInt costSoFar);

    /// For a walk that reads the costs itself (Pathfinder::walkTowardGoal): per cell, column by column of the extent,
    /// the cost tag in the high 16 bits and the cost so far in the low 16; a cost counts if its tag is getCostTag().
    /// Valid until the next beginSearch, endSearch or useKey.
    const UnsignedInt* getKnownCosts() const {
        return this->knownCosts.data();
    }

    UnsignedInt getCostTag() const {
        return this->generation & 0xFFFFu;
    }

    const IRegion2D& getExtent() const {
        return this->extent;
    }

    Int getColumnHeight() const {
        return this->height;
    }

  private:
    /// The index of the cell's entries, or -1 if the cell is outside the extent.
    Int cellIndex(Int cellX, Int cellY) const {
        if (cellX < this->extent.lo.x || cellX > this->extent.hi.x || cellY < this->extent.lo.y ||
            cellY > this->extent.hi.y || this->verdicts.empty()) {
            return -1;
        }
        return (cellX - this->extent.lo.x) * this->height + (cellY - this->extent.lo.y);
    }

    void nextGeneration();

    /// Per cell: the generation of its verdict times two, plus one if the walk may enter it.
    std::vector<UnsignedInt> verdicts;

    /// Per cell: the cost tag (the generation's low 16 bits, never 0) times 65536, plus the cost so far.
    std::vector<UnsignedInt> knownCosts;

    IRegion2D extent = {};

    /// Cells in a column of the extent.
    Int height = 0;

    LineWalkCellKey key = {};

    UnsignedInt generation = 0;
};
