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

#include <cstdlib>

// The walk along a straight line of pathfinder cells (Bresenham), moved out of Pathfinder (AIPathfind.cpp).
// It reads the cells through the pathfinder's public accessors and hands each cell to a callback or a callable.
// It holds only a reference, so callers make one where they walk: CellLineWalker(pathfinder).visitCellsAlongLine(...).
class CellLineWalker {
  public:
    explicit CellLineWalker(Pathfinder& pathfinder);

    /// Walks from the cell of one world position to the cell of the other (each clamped to the grid), see below.
    Int iterateCellsAlongLine(const Coord3D& startWorld,
                              const Coord3D& endWorld,
                              PathfindLayerEnum layer,
                              Pathfinder::CellAlongLineProc proc,
                              void* userData);

    /// Calls proc(pathfinder, from, to, x, y, userData) for each cell of the line, see visitCellsAlongLine.
    Int iterateCellsAlongLine(const ICoord2D& start,
                              const ICoord2D& end,
                              PathfindLayerEnum layer,
                              Pathfinder::CellAlongLineProc proc,
                              void* userData);

    /// Calls visitor(from, to, x, y) for each cell of the line from start to end, the previous cell as from (null for
    /// the first). The major axis moves one cell per step; when the minor axis moves too, its cell is visited on its
    /// own before the major step. A nonzero result of the visitor stops the walk and is returned; a cell outside the
    /// grid ends it with 0, as does reaching the end. A template, so a lambda can be inlined.
    template<typename CellVisitor>
    Int visitCellsAlongLine(const ICoord2D& start,
                            const ICoord2D& end,
                            PathfindLayerEnum layer,
                            CellVisitor&& visitor);

  private:
    Pathfinder& pathfinder;
};

template<typename CellVisitor>
Int CellLineWalker::visitCellsAlongLine(const ICoord2D& start,
                                        const ICoord2D& end,
                                        PathfindLayerEnum layer,
                                        CellVisitor&& visitor) {
    const Int deltaX = std::abs(end.x - start.x);
    const Int deltaY = std::abs(end.y - start.y);
    Int x = start.x;
    Int y = start.y;

    // The step of the minor axis (when the numerator reaches the denominator) and of the major axis (every step).
    Int minorStepX = 1;
    Int majorStepX = 1;
    if (end.x < start.x) {
        minorStepX = -1;
        majorStepX = -1;
    }
    Int minorStepY = 1;
    Int majorStepY = 1;
    if (end.y < start.y) {
        minorStepY = -1;
        majorStepY = -1;
    }

    Int denominator = 0;
    Int numerator = 0;
    Int numeratorIncrement = 0;
    Int majorStepCount = 0;
    if (deltaX >= deltaY) {
        // x is the major axis: at least one x-value for every y-value.
        minorStepX = 0;
        majorStepY = 0;
        denominator = deltaX;
        numerator = deltaX / 2;
        numeratorIncrement = deltaY;
        majorStepCount = deltaX;
    } else {
        // y is the major axis: at least one y-value for every x-value.
        majorStepX = 0;
        minorStepY = 0;
        denominator = deltaY;
        numerator = deltaY / 2;
        numeratorIncrement = deltaX;
        majorStepCount = deltaY;
    }

    PathfindCell* from = nullptr;
    for (Int majorStep = 0; majorStep <= majorStepCount; majorStep++) {
        PathfindCell* to = this->pathfinder.getCell(layer, x, y);
        if (to == nullptr) {
            return 0;
        }
        Int result = visitor(from, to, x, y);
        if (result != 0) {
            return result;
        }

        numerator += numeratorIncrement;
        if (numerator >= denominator) {
            numerator -= denominator;
            x += minorStepX;
            y += minorStepY;
            from = to;
            to = this->pathfinder.getCell(layer, x, y);
            if (to == nullptr) {
                return 0;
            }
            result = visitor(from, to, x, y);
            if (result != 0) {
                return result;
            }
        }
        x += majorStepX;
        y += majorStepY;

        from = to;
    }

    return 0;
}
