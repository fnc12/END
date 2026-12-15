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

// Standalone (no PreRTS.h, no engine objects), so the unit tests build it too (Tests/Catch2/shore_distances_tests.cpp).
#include "GameLogic/Pathfinder/ShoreDistances.h"

#include <algorithm>

void ShoreDistances::reset() {
    std::vector<UnsignedByte>().swap(this->distances);
    this->extent = {};
    this->height = 0;
}

void ShoreDistances::compute(const IRegion2D& extent, const std::vector<UnsignedByte>& water) {
    this->extent = extent;
    const Int width = extent.hi.x - extent.lo.x + 1;
    this->height = extent.hi.y - extent.lo.y + 1;
    if (width <= 0 || this->height <= 0 || water.size() != static_cast<size_t>(width) * this->height) {
        this->reset();
        return;
    }
    const Int height = this->height;
    this->distances.assign(water.size(), 0);
    for (size_t index = 0; index < water.size(); ++index) {
        this->distances.at(index) = static_cast<UnsignedByte>(water.at(index) != 0 ? maximumDistance : 0);
    }
    // A chamfer transform with every one of the 8 steps costing 1: the Chebyshev distance. A neighbour outside the
    // extent is water and is never nearer the shore. First pass forward, the second backward.
    auto relax = [this, width, height](Int x, Int y, Int neighbourX, Int neighbourY) {
        if (neighbourX < 0 || neighbourX >= width || neighbourY < 0 || neighbourY >= height) {
            return;
        }
        UnsignedByte& distance = this->distances.at(static_cast<size_t>(x) * height + y);
        const UnsignedByte neighbour = this->distances.at(static_cast<size_t>(neighbourX) * height + neighbourY);
        if (neighbour + 1 < distance) {
            distance = static_cast<UnsignedByte>(neighbour + 1);
        }
    };
    for (Int x = 0; x < width; ++x) {
        for (Int y = 0; y < height; ++y) {
            relax(x, y, x - 1, y - 1);
            relax(x, y, x - 1, y);
            relax(x, y, x - 1, y + 1);
            relax(x, y, x, y - 1);
        }
    }
    for (Int x = width - 1; x >= 0; --x) {
        for (Int y = height - 1; y >= 0; --y) {
            relax(x, y, x + 1, y + 1);
            relax(x, y, x + 1, y);
            relax(x, y, x + 1, y - 1);
            relax(x, y, x, y + 1);
        }
    }
}

Int ShoreDistances::distance(Int cellX, Int cellY) const {
    const Int x = cellX - this->extent.lo.x;
    const Int y = cellY - this->extent.lo.y;
    if (this->distances.empty() || x < 0 || y < 0 || x > this->extent.hi.x - this->extent.lo.x || y >= this->height) {
        return maximumDistance;
    }
    return this->distances.at(static_cast<size_t>(x) * this->height + y);
}
