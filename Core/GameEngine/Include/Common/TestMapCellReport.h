/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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
#include "GameLogic/Pathfinder/PathfindCell.h"

#include <optional>
#include <string>
#include <string_view>

// -testMapCells (Common/TestMap.h): the pathfinder's cell at each point, as the map
// loaded made it (Pathfinder::classifyMapCell: a cliff from the stored bit, water when a corner is under
// water, an obstacle from objects), the ground and water there, and whether a ground or a water
// locomotor may enter it. Read only.
class TestMapCellReport {
  public:
    // The points of -testMapCells, "x,y;x,y": each one printed; a malformed one is named.
    void print(std::string_view points) const;

    // One point "x,y"; nothing when it is not two numbers joined by a comma.
    std::optional<Coord2D> parsePoint(const std::string& point) const;

    std::string_view cellTypeName(PathfindCell::CellType cellType) const;

  private:
    void printCell(Real x, Real y) const;
};
