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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/Pathfinder/CellLineWalker.h"

CellLineWalker::CellLineWalker(Pathfinder& pathfinder) : pathfinder(pathfinder) {
}

/**
 * Given two world-space points, call callback for each cell.
 * Uses Bresenham line algorithm from www.gamedev.net.
 */
Int CellLineWalker::iterateCellsAlongLine(const Coord3D& startWorld,
                                          const Coord3D& endWorld,
                                          PathfindLayerEnum layer,
                                          Pathfinder::CellAlongLineProc proc,
                                          void* userData) {
    ICoord2D start{};
    ICoord2D end{};
    this->pathfinder.worldToCell(&startWorld, &start);
    this->pathfinder.worldToCell(&endWorld, &end);
    return this->iterateCellsAlongLine(start, end, layer, proc, userData);
}

/**
 * Given two grid cells, call callback for each cell.
 * Uses Bresenham line algorithm from www.gamedev.net.
 */
Int CellLineWalker::iterateCellsAlongLine(const ICoord2D& start,
                                          const ICoord2D& end,
                                          PathfindLayerEnum layer,
                                          Pathfinder::CellAlongLineProc proc,
                                          void* userData) {
    return this->visitCellsAlongLine(start,
                                     end,
                                     layer,
                                     [this, proc, userData](PathfindCell* from, PathfindCell* to, Int x, Int y) {
                                         return (*proc)(&this->pathfinder, from, to, x, y, userData);
                                     });
}
