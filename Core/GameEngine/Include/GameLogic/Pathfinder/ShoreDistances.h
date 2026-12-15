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

#include <vector>

// GeneralsX @bugfix fnc12 15/12/2026 How far each water cell of the pathfinder's map is from the shore: the Chebyshev
// distance in cells to the nearest cell that is not water (Pathfinder::classifyMapCell's rule, from the terrain only:
// water when a corner is under water). A ship (a unit that moves on water only) keeps its footprint's radius of water
// between itself and the shore where the sea has room (Pathfinder::isTooNearShore): the pathfinder took a ship as a
// point on the water cells, and a water cell may be mostly land (one corner under water), so ships sailed along the
// coasts on the beach (the owner's Bay of Pigs playtest, 15/12/2026).
class ShoreDistances {
  public:
    /// The largest distance kept; a cell farther from the shore has this one.
    static constexpr Int maximumDistance = 15;

    /// Forgets everything and frees the memory.
    void reset();

    /// The distances on a map of this extent; water says per cell, column by column of the extent (x major), whether it
    /// is water (non-zero). Outside the extent is taken as water (the map's edge is no shore).
    void compute(const IRegion2D& extent, const std::vector<UnsignedByte>& water);

    /// The cell's distance to the nearest cell that is not water: 0 for a cell that is not water, at most
    /// maximumDistance, maximumDistance outside the extent.
    Int distance(Int cellX, Int cellY) const;

  private:
    IRegion2D extent{};
    Int height = 0;
    std::vector<UnsignedByte> distances;
};
