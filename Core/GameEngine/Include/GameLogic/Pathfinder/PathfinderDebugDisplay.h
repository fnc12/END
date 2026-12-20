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
// search, the map's cells and the last path found, moved out of Pathfinder (AIPathfind.cpp) as they were. It reads the
// pathfinder's lists and layers and draws icons; it changes nothing the game logic sees.
class PathfinderDebugDisplay {
  public:
    /// The pathfinder's cell grid (its public accessors), its open and closed lists and its layers.
    PathfinderDebugDisplay(Pathfinder& pathfinder,
                           PathfindCellList& openPathfindCellList,
                           PathfindCellList& closedPathfindCellList,
                           PathfindLayer (&pathfindLayers)[LAYER_LAST + 1]);

    /// Forgets the debug path and its position (a new map).
    void reset();

    /// Shows all cells touched in the last search.
    void showSearch(Bool pathFound);

#if defined(RTS_DEBUG)
    /// Shows the layers and the ground cells (AI_DEBUG_CELLS: the units in them, AI_DEBUG_TERRAIN: their terrain).
    void showCellIcons();
#endif

    const Coord3D& getDebugPathPosition() const;

    void setDebugPathPosition(const Coord3D& debugPathPosition);

    /// The copy of the last path found (null when there is none).
    Path* getDebugPath();

    /// Keeps a copy of the path for debugging (only when TheGlobalData->m_debugAI is on).
    void setDebugPath(Path& path);

  private:
    Pathfinder& pathfinder;
    PathfindCellList& openPathfindCellList;  ///< Cells ready to be explored
    PathfindCellList& closedPathfindCellList;  ///< Cells already explored
    PathfindLayer (&pathfindLayers)[LAYER_LAST + 1];

    Int frameToShowObstacles = 0;  ///< Time to redraw obstacles.  For debug output.

    Coord3D debugPathPosition{};  ///< Used for visual debugging
    Path* debugPath = nullptr;  ///< Used for visual debugging (a memory pool object: newInstance, deleteInstance)
};
