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

// Standalone (no PreRTS.h, no engine objects), so the unit tests build it too (Tests/Catch2/footprint_cell_counts_tests.cpp).
#include "GameLogic/Pathfinder/FootprintCellCounts.h"

namespace {
    /// The questions of a search look at as many cells as the extent has before the counts are made (making them looks
    /// at every cell once); a question also costs about as much as looking at this many more cells.
    constexpr UnsignedInt extentsBeforeMaking = 1;

    constexpr UnsignedInt cellsPerQuestion = 16;
}

void FootprintCellCounts::reset() {
    std::vector<UnsignedInt>().swap(this->unitSums);
    std::vector<UnsignedInt>().swap(this->destinationSums);
    this->objectID = INVALID_ID;
    this->ignoredObstacleID = INVALID_ID;
    this->extent = {};
    this->width = 0;
    this->height = 0;
    this->cellsAskedAbout = 0;
    this->made = false;
}

void FootprintCellCounts::beginSearch() {
    this->cellsAskedAbout = 0;
    this->made = false;
}

Bool FootprintCellCounts::shouldMake(Int cellsInExtent, Int footprintCells) {
    if (this->made || cellsInExtent <= 0) {
        return false;
    }
    const UnsignedInt enough = static_cast<UnsignedInt>(cellsInExtent) * extentsBeforeMaking;
    if (this->cellsAskedAbout >= enough) {
        return false;  // already made, or making failed: never again in this search
    }
    this->cellsAskedAbout += cellsPerQuestion + (footprintCells > 0 ? static_cast<UnsignedInt>(footprintCells) : 0);
    return this->cellsAskedAbout >= enough;
}
