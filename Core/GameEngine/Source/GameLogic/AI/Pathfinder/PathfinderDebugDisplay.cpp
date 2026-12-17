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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/Pathfinder/PathfinderDebugDisplay.h"

#include "Common/GlobalData.h"
#include "GameLogic/AI.h"
#include "GameLogic/AIPathfind.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/TerrainLogic.h"

PathfinderDebugDisplay::PathfinderDebugDisplay(Pathfinder& m_pathfinder,
                                               PathfindCellList& m_openList,
                                               PathfindCellList& m_closedList,
                                               PathfindLayer (&m_layers)[LAYER_LAST + 1]) :
    m_pathfinder(m_pathfinder), m_openList(m_openList), m_closedList(m_closedList), m_layers(m_layers) {}

void PathfinderDebugDisplay::reset() {
    frameToShowObstacles = 0;

    debugPathPos.x = 0.0f;
    debugPathPos.y = 0.0f;
    debugPathPos.z = 0.0f;

    deleteInstance(debugPath);
    debugPath = nullptr;

    m_frameToShowObstacles = 0;
}

/**
 * Show all cells touched in the last search
 */
void PathfinderDebugDisplay::debugShowSearch(Bool pathFound) {
    if (!TheGlobalData->m_debugAI) {
        return;
    }
#if defined(RTS_DEBUG)
    extern void addIcon(const Coord3D* pos, Real width, Int numFramesDuration, RGBColor color);

    // show all explored cells for debugging
    PathfindCell* s;
    RGBColor color;
    color.red = color.blue = color.green = 1;
    if (!pathFound) {
        addIcon(nullptr, 0, 0, color);  // erase.
    }

    for (s = m_openList.getHead(); s; s = s->getNextOpen()) {
        // create objects to show path - they decay
        RGBColor color;
        color.red = color.green = 0;
        color.blue = 1;

        Coord3D pos;
        pos.x = ((Real)s->getXIndex() + 0.5f) * PATHFIND_CELL_SIZE_F;
        pos.y = ((Real)s->getYIndex() + 0.5f) * PATHFIND_CELL_SIZE_F;
        pos.z = TheTerrainLogic->getLayerHeight(pos.x, pos.y, s->getLayer()) + 0.5f;
        addIcon(&pos, PATHFIND_CELL_SIZE_F * .6f, 200, color);
    }

    for (s = m_closedList.getHead(); s; s = s->getNextOpen()) {
        // create objects to show path - they decay
        RGBColor color;
        color.red = color.blue = 1;
        color.green = 0;
        if (!pathFound) {
            color.blue = 0;
        }

        Int length = 200;
        if (!pathFound) {
            length *= 2;
        }

        Coord3D pos;
        pos.x = ((Real)s->getXIndex() + 0.5f) * PATHFIND_CELL_SIZE_F;
        pos.y = ((Real)s->getYIndex() + 0.5f) * PATHFIND_CELL_SIZE_F;
        pos.z = TheTerrainLogic->getLayerHeight(pos.x, pos.y, s->getLayer()) + 0.5f;
        addIcon(&pos, PATHFIND_CELL_SIZE_F * .6f, length, color);
    }
#endif
}

#if defined(RTS_DEBUG)
void PathfinderDebugDisplay::doDebugIcons() {
    const Int FRAMES_TO_SHOW_OBSTACLES = 100;
    extern void addIcon(const Coord3D* pos, Real width, Int numFramesDuration, RGBColor color);
    // render AI debug information
    if (TheGlobalData->m_debugAI != AI_DEBUG_CELLS && TheGlobalData->m_debugAI != AI_DEBUG_TERRAIN) {
        return;
    }

    RGBColor color;
    color.red = color.green = color.blue = 0;
    addIcon(nullptr, 0, 0, color);  // clear.
    Coord3D topLeftCorner;
    Bool showCells = TheGlobalData->m_debugAI == AI_DEBUG_CELLS;
    Int i;
    for (i = 0; i <= LAYER_LAST; i++) {
        m_layers[i].doDebugIcons();
    }
    if (!showCells) {
        frameToShowObstacles = TheGameLogic->getFrame() + FRAMES_TO_SHOW_OBSTACLES;
        //return;
    }
    // show the pathfind grid
    for (int j = 0; j < m_pathfinder.getExtent()->y; j++) {
        topLeftCorner.y = (Real)j * PATHFIND_CELL_SIZE_F;

        for (int i = 0; i < m_pathfinder.getExtent()->x; i++) {
            topLeftCorner.x = (Real)i * PATHFIND_CELL_SIZE_F;

            color.red = color.green = color.blue = 0;
            Bool empty = true;

            const PathfindCell* cell = TheAI->pathfinder()->getCell(LAYER_GROUND, i, j);
            if (cell) {
                switch (cell->getType()) {
                    case PathfindCell::CELL_CLIFF:
                        color.red = 1;
                        empty = false;
                        break;
                    case PathfindCell::CELL_BRIDGE_IMPASSABLE:
                        color.blue = color.red = 1;
                        empty = false;
                        break;
                    case PathfindCell::CELL_IMPASSABLE:
                        color.green = 1;
                        empty = false;
                        break;

                    case PathfindCell::CELL_WATER:
                        color.blue = 1;
                        empty = false;
                        break;

                    case PathfindCell::CELL_RUBBLE:
                        color.red = 1;
                        color.green = 0.5;
                        empty = false;
                        break;

                    case PathfindCell::CELL_OBSTACLE:
                        color.red = color.green = 1;
                        empty = false;
                        break;
                    default:
                        if (cell->getPinched()) {
                            color.blue = color.green = 0.7f;
                            empty = false;
                        }
                        break;
                }
            }
            if (showCells) {
                empty = true;
                color.red = color.green = color.blue = 0;
                if (empty && cell) {
                    if (cell->getFlags() != PathfindCell::NO_UNITS) {
                        empty = false;
                        if (cell->getFlags() == PathfindCell::UNIT_GOAL) {
                            color.red = 1;
                        } else if (cell->getFlags() == PathfindCell::UNIT_PRESENT_FIXED) {
                            color.green = color.blue = color.red = 1;
                        } else if (cell->getFlags() == PathfindCell::UNIT_PRESENT_MOVING) {
                            color.green = 1;
                        } else {
                            color.green = color.red = 1;
                        }
                    }
                    if (cell->isAircraftGoal()) {
                        empty = false;
                        color.red = 0;
                        color.green = color.blue = 1;
                    }
                }
            }
            if (!empty) {
                Coord3D loc;
                loc.x = topLeftCorner.x + PATHFIND_CELL_SIZE_F / 2.0f;
                loc.y = topLeftCorner.y + PATHFIND_CELL_SIZE_F / 2.0f;
                loc.z = TheTerrainLogic->getGroundHeight(loc.x, loc.y);
                addIcon(&loc, PATHFIND_CELL_SIZE_F * 0.8f, FRAMES_TO_SHOW_OBSTACLES - 1, color);
            }
        }
    }
}
#endif

const Coord3D* PathfinderDebugDisplay::getDebugPathPosition() {
    return &debugPathPos;
}

void PathfinderDebugDisplay::setDebugPathPosition(const Coord3D* pos) {
    debugPathPos = *pos;
}

Path* PathfinderDebugDisplay::getDebugPath() {
    return debugPath;
}

void PathfinderDebugDisplay::setDebugPath(Path* newDebugpath) {
    if (TheGlobalData->m_debugAI) {
        // copy the path for debugging
        deleteInstance(debugPath);
        debugPath = newInstance(Path);

        for (PathNode* copyNode = newDebugpath->getFirstNode(); copyNode; copyNode = copyNode->getNextOptimized()) {
            debugPath->appendNode(copyNode->getPosition(), copyNode->getLayer());
        }
    }
}
