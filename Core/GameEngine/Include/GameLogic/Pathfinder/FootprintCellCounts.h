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

#include <vector>

// GeneralsX @performance fnc12 14/12/2026 How many ground cells of a rectangle matter to the searching object's moves,
// during one path search. Pathfinder::checkForMovement and checkDestination look at every cell under the object's
// footprint (a battleship's is 13 x 13 cells) for every cell a search reaches; nearly always every one of those cells is
// one they skip (no units, or only the object itself or the obstacle it ignores), and then their answer is known without
// looking: can move, no allies, no enemies; may end its move there. The cells do not change during a search, so the
// counts (summed area tables) are made once, for the searching object, and only for a search that asks often enough to
// pay for it: once its questions have looked at more cells than the extent has (shouldMake).
class FootprintCellCounts {
  public:
    /// What a cell is, for the counts: bits of the cell test given to make. A cell checkForMovement does not skip:
    static constexpr UnsignedInt cellMattersToMovement = 1;

    /// A cell checkDestination does not skip:
    static constexpr UnsignedInt cellMattersToDestination = 2;

    /// Forgets everything and frees the memory (a new map).
    void reset();

    /// A new search: the counts of the old one are forgotten.
    void beginSearch();

    /// The search is over: its counts are forgotten.
    void endSearch() {
        this->beginSearch();
    }

    /// One more question in this search, about a footprint of this many cells; true once the questions have looked at
    /// more cells than making the counts does (they are not made yet).
    Bool shouldMake(Int cellsInExtent, Int footprintCells);

    /// Counts the cells of the extent for this object (and the obstacle it ignores); cellTest(x, y) returns
    /// cellMattersToMovement and cellMattersToDestination bits.
    template<typename CellTest>
    void make(const IRegion2D& extent, ObjectID objectID, ObjectID ignoredObstacleID, CellTest&& cellTest) {
        this->objectID = objectID;
        this->ignoredObstacleID = ignoredObstacleID;
        this->extent = extent;
        this->width = extent.hi.x - extent.lo.x + 1;
        this->height = extent.hi.y - extent.lo.y + 1;
        if (this->width <= 0 || this->height <= 0) {
            return;
        }
        const size_t stride = static_cast<size_t>(this->height) + 1;
        const size_t size = (static_cast<size_t>(this->width) + 1) * stride;
        this->unitSums.assign(size, 0);
        this->destinationSums.assign(size, 0);
        for (Int column = 0; column < this->width; ++column) {
            UnsignedInt unitsInColumn = 0;
            UnsignedInt blockingInColumn = 0;
            const size_t left = static_cast<size_t>(column) * stride;
            const size_t right = left + stride;
            for (Int row = 0; row < this->height; ++row) {
                const UnsignedInt bits = cellTest(extent.lo.x + column, extent.lo.y + row);
                unitsInColumn += (bits & cellMattersToMovement) ? 1u : 0u;
                blockingInColumn += (bits & cellMattersToDestination) ? 1u : 0u;
                const size_t next = static_cast<size_t>(row) + 1;
                this->unitSums.at(right + next) = this->unitSums.at(left + next) + unitsInColumn;
                this->destinationSums.at(right + next) = this->destinationSums.at(left + next) + blockingInColumn;
            }
        }
        this->made = true;
    }

    /// True if the counts are made for this object and the rectangle (inclusive cell bounds) lies in their extent.
    Bool covers(ObjectID objectID, ObjectID ignoredObstacleID, Int loX, Int loY, Int hiX, Int hiY) const {
        return this->made && objectID == this->objectID && ignoredObstacleID == this->ignoredObstacleID &&
               loX >= this->extent.lo.x && loY >= this->extent.lo.y && hiX <= this->extent.hi.x &&
               hiY <= this->extent.hi.y && loX <= hiX && loY <= hiY;
    }

    /// Cells of the rectangle checkForMovement does not skip (covers must be true).
    UnsignedInt countCellsMatteringToMovement(Int loX, Int loY, Int hiX, Int hiY) const {
        return this->sum(this->unitSums, loX, loY, hiX, hiY);
    }

    /// Cells of the rectangle checkDestination does not skip (covers must be true).
    UnsignedInt countCellsMatteringToDestination(Int loX, Int loY, Int hiX, Int hiY) const {
        return this->sum(this->destinationSums, loX, loY, hiX, hiY);
    }

  private:
    UnsignedInt sum(const std::vector<UnsignedInt>& sums, Int loX, Int loY, Int hiX, Int hiY) const {
        const size_t stride = static_cast<size_t>(this->height) + 1;
        const size_t left = static_cast<size_t>(loX - this->extent.lo.x) * stride;
        const size_t right = static_cast<size_t>(hiX - this->extent.lo.x + 1) * stride;
        const size_t bottom = static_cast<size_t>(loY - this->extent.lo.y);
        const size_t top = static_cast<size_t>(hiY - this->extent.lo.y + 1);
        return sums[right + top] - sums[left + top] - sums[right + bottom] + sums[left + bottom];
    }

    /// Per extent column + 1 and row + 1: the cells left of and below it that matter to movement (a summed area table).
    std::vector<UnsignedInt> unitSums;

    /// The same for cells that matter to a destination.
    std::vector<UnsignedInt> destinationSums;

    ObjectID objectID = INVALID_ID;

    ObjectID ignoredObstacleID = INVALID_ID;

    IRegion2D extent = {};

    Int width = 0;

    Int height = 0;

    /// The cells the questions of this search looked at before the counts were made.
    UnsignedInt cellsAskedAbout = 0;

    Bool made = false;
};
