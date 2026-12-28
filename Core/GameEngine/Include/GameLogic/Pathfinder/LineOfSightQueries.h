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

// The straight-line questions of the pathfinder, moved out of Pathfinder (AIPathfind.cpp): whether an obstacle blocks
// the view or an attack, whether a line is passable or clear of the shore, whether a segment or a circle meets a tall
// building. Each walks the line with CellLineWalker. It holds only a reference, so callers make one where they ask:
// LineOfSightQueries(pathfinder).isLinePassable(...).
class LineOfSightQueries {
  public:
    explicit LineOfSightQueries(Pathfinder& pathfinder);

    Bool isViewBlockedByObstacle(const Object* obj, const Object* objOther);

    Bool isAttackViewBlockedByObstacle(const Object* attacker,
                                       const Coord3D& attackerPos,
                                       const Object* victim,
                                       const Coord3D& victimPos);

    Bool segmentIntersectsTallBuilding(const PathNode* curNode,
                                       PathNode* nextNode,
                                       ObjectID ignoreBuilding,
                                       Coord3D* insertPos1,
                                       Coord3D* insertPos2,
                                       Coord3D* insertPos3);

    Bool circleClipsTallBuilding(const Coord3D* from,
                                 const Coord3D* to,
                                 Real circleRadius,
                                 ObjectID ignoreBuilding,
                                 Coord3D* adjustTo);

    Bool isLinePassable(const Object* obj,
                        LocomotorSurfaceTypeMask acceptableSurfaces,
                        PathfindLayerEnum layer,
                        const Coord3D& startWorld,
                        const Coord3D& endWorld,
                        Bool blocked,
                        Bool allowPinched);

    Bool isLineClearOfShore(const Object* obj,
                            LocomotorSurfaceTypeMask acceptableSurfaces,
                            PathfindLayerEnum layer,
                            const Coord3D& startWorld,
                            const Coord3D& endWorld);

    Bool isGroundPathPassable(Bool isCrusher,
                              const Coord3D& startWorld,
                              PathfindLayerEnum startLayer,
                              const Coord3D& endWorld,
                              Int pathDiameter);

  private:
    static Int linePassableCallback(Pathfinder* pathfinder,
                                    PathfindCell* from,
                                    PathfindCell* to,
                                    Int to_x,
                                    Int to_y,
                                    void* userData);
    static Int groundPathPassableCallback(Pathfinder* pathfinder,
                                          PathfindCell* from,
                                          PathfindCell* to,
                                          Int to_x,
                                          Int to_y,
                                          void* userData);
    static Int lineBlockedByObstacleCallback(Pathfinder* pathfinder,
                                             PathfindCell* from,
                                             PathfindCell* to,
                                             Int to_x,
                                             Int to_y,
                                             void* userData);
    static Int attackBlockedByObstacleCallback(Pathfinder* pathfinder,
                                               PathfindCell* from,
                                               PathfindCell* to,
                                               Int to_x,
                                               Int to_y,
                                               void* userData);
    static Int segmentIntersectsBuildingCallback(Pathfinder* pathfinder,
                                                 PathfindCell* from,
                                                 PathfindCell* to,
                                                 Int to_x,
                                                 Int to_y,
                                                 void* userData);

    Pathfinder& pathfinder;
};
