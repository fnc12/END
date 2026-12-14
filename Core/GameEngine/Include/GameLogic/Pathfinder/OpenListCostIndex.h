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
#include "GameLogic/Pathfinder/OpenListCostBucket.h"

#include <array>
#include <cstdint>
#include <vector>

class PathfindCell;

// GeneralsX @performance fnc12 14/12/2026 Where a cell goes in the pathfinder's open list, without walking it.
// Retail's insertion sort (PathfindCell::forwardInsertionSortRetailCompatible) walks the list from its head past every
// cell whose total cost is not above the new one and inserts the new cell there; on "Straight to Hormuz" a long search
// walked 6 million cells that way. A total cost is an UnsignedShort, so the index keeps, for every cost, the first and
// the last listed cell with it, and a two level bit set of the costs that have cells: the new cell goes right after the
// last cell of the highest cost not above its own, exactly where the walk puts it, so equal costs keep their order.
// The walk gives that place only while the list is sorted; it stops after PATHFIND_CELLS_PER_FRAME cells and then puts
// a cell out of order. So the index is only asked while it can answer for the walk (see PathfindCell::putOnSortedOpenList):
// a list longer than that is walked as before, and a list the walk put out of order is walked to the end of its search.
class OpenListCostIndex {
  public:
    /// The open list gets an index (the closed list has none).
    void enable();

    /// True if this list has an index and its cells are in cost order, so the index knows where a cell goes.
    Bool isUsable() const;

    /// The list is empty again (a new search): the index is usable again.
    void clear();

    /// The list may be out of order (or the index missed a change): walk it until it is cleared.
    void stopUsing();

    /// How many cells the list holds.
    UnsignedInt getCellCount() const;

    /// The last listed cell whose total cost is not above this one, or null if the new cell goes first.
    PathfindCell* findLastCellNotAbove(UnsignedInt totalCost) const;

    /// The cell was linked right after the last cell of its cost (or first).
    void add(PathfindCell& cell, UnsignedInt totalCost);

    /// The cell is about to be unlinked; previousCell and nextCell are its neighbours in the list (null at an end).
    void remove(PathfindCell& cell, UnsignedInt totalCost, PathfindCell* previousCell, PathfindCell* nextCell);

  private:
    /// The highest cost not above this one that has cells, or -1.
    Int findHighestUsedCostNotAbove(UnsignedInt totalCost) const;

    /// The number of the highest bit set (value is not 0).
    Int highestBit(std::uint64_t value) const;

    static constexpr UnsignedInt costCount = 65536;

    static constexpr UnsignedInt wordCount = costCount / 64;

    static constexpr UnsignedInt summaryWordCount = wordCount / 64;

    std::vector<OpenListCostBucket> buckets;

    std::vector<std::uint64_t> usedCostWords;

    std::array<std::uint64_t, summaryWordCount> usedWordSummary = {};

    UnsignedInt cellCount = 0;

    Bool enabled = false;

    Bool usable = false;
};
