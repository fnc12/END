/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**	Copyright 2026 fnc12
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

#include "GameLogic/AIPathfind.h"

// The walk along a straight line of pathfinder cells (Bresenham), moved out of Pathfinder (AIPathfind.cpp) as it was.
// It reads the cells through the pathfinder's public accessors and hands each cell to a callback or a callable.
class CellLineWalker {
  public:
    explicit CellLineWalker(Pathfinder& pathfinder);

    Int iterateCellsAlongLine(const Coord3D& startWorld,
                              const Coord3D& endWorld,
                              PathfindLayerEnum layer,
                              Pathfinder::CellAlongLineProc proc,
                              void* userData);

    Int iterateCellsAlongLine(const ICoord2D& start,
                              const ICoord2D& end,
                              PathfindLayerEnum layer,
                              Pathfinder::CellAlongLineProc proc,
                              void* userData);

    template<typename CellVisitor>
    Int visitCellsAlongLine(const ICoord2D& start,
                            const ICoord2D& end,
                            PathfindLayerEnum layer,
                            CellVisitor&& visitor);  ///< GeneralsX: iterateCellsAlongLine for a callable

  private:
    Pathfinder& pathfinder;
};

// END @performance fnc12 14/12/2026 iterateCellsAlongLine for any callable (a lambda can be inlined):
// visitor(from, to, x, y) returns 0 to go on.
template<typename CellVisitor>
Int CellLineWalker::visitCellsAlongLine(const ICoord2D& start,
                                    const ICoord2D& end,
                                    PathfindLayerEnum layer,
                                    CellVisitor&& visitor) {
    Int delta_x = abs(end.x - start.x);  // The difference between the x's
    Int delta_y = abs(end.y - start.y);  // The difference between the y's
    Int x = start.x;  // Start x off at the first pixel
    Int y = start.y;  // Start y off at the first pixel

    Int xinc1, xinc2;
    if (end.x >= start.x)  // The x-values are increasing
    {
        xinc1 = 1;
        xinc2 = 1;
    } else  // The x-values are decreasing
    {
        xinc1 = -1;
        xinc2 = -1;
    }

    Int yinc1, yinc2;
    if (end.y >= start.y)  // The y-values are increasing
    {
        yinc1 = 1;
        yinc2 = 1;
    } else  // The y-values are decreasing
    {
        yinc1 = -1;
        yinc2 = -1;
    }

    Bool checkY = true;
    Int den, num, numadd, numpixels;
    if (delta_x >= delta_y)  // There is at least one x-value for every y-value
    {
        xinc1 = 0;  // Don't change the x when numerator >= denominator
        yinc2 = 0;  // Don't change the y for every iteration
        den = delta_x;
        num = delta_x / 2;
        numadd = delta_y;
        numpixels = delta_x;  // There are more x-values than y-values
    } else  // There is at least one y-value for every x-value
    {
        checkY = false;
        xinc2 = 0;  // Don't change the x for every iteration
        yinc1 = 0;  // Don't change the y when numerator >= denominator
        den = delta_y;
        num = delta_y / 2;
        numadd = delta_x;
        numpixels = delta_y;  // There are more y-values than x-values
    }

    PathfindCell* from = nullptr;
    for (Int curpixel = 0; curpixel <= numpixels; curpixel++) {
        PathfindCell* to = this->pathfinder.getCell(layer, x, y);
        if (to == nullptr) {
            return 0;
        }

        Int ret = visitor(from, to, x, y);
        if (ret != 0) {
            return ret;
        }

        num += numadd;  // Increase the numerator by the top of the fraction
        if (num >= den)  // Check if numerator >= denominator
        {
            num -= den;  // Calculate the new numerator value
            x += xinc1;  // Change the x as appropriate
            y += yinc1;  // Change the y as appropriate
            from = to;
            to = this->pathfinder.getCell(layer, x, y);
            if (to == nullptr) {
                return 0;
            }
            Int ret = visitor(from, to, x, y);
            if (ret != 0) {
                return ret;
            }
        }
        x += xinc2;  // Change the x as appropriate
        y += yinc2;  // Change the y as appropriate

        from = to;
    }

    return 0;
}
