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
#include "GameLogic/Pathfinder/PathfindLayer.h"

class Path;
class PathfindCellList;
class Pathfinder;

// END @refactor fnc12 17/12/2026 The pathfinder's debug output (TheGlobalData->m_debugAI): the cells of the last
// search, the map's cells and the last path found, moved out of Pathfinder (AIPathfind.cpp) as they were.
class PathfinderDebugDisplay {
  public:
    PathfinderDebugDisplay(Pathfinder& m_pathfinder,
                           PathfindCellList& m_openList,
                           PathfindCellList& m_closedList,
                           PathfindLayer (&m_layers)[LAYER_LAST + 1]);

    void reset();

    void debugShowSearch(Bool pathFound);  ///< Show all cells touched in the last search

#if defined(RTS_DEBUG)
    void doDebugIcons();
#endif

    const Coord3D* getDebugPathPosition();
    void setDebugPathPosition(const Coord3D* pos);
    Path* getDebugPath();
    void setDebugPath(Path* newDebugpath);

  private:
    Pathfinder& m_pathfinder;
    PathfindCellList& m_openList;  ///< Cells ready to be explored
    PathfindCellList& m_closedList;  ///< Cells already explored
    PathfindLayer (&m_layers)[LAYER_LAST + 1];

    Int frameToShowObstacles = 0;
    Int m_frameToShowObstacles = 0;  ///< Time to redraw obstacles.  For debug output.

    Coord3D debugPathPos{};  ///< Used for visual debugging
    Path* debugPath = nullptr;  ///< Used for visual debugging
};
