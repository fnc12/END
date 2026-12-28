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

    /// Whether an obstacle on the line between the two objects blocks the view (never for an object high above the
    /// terrain); asked as isAttackViewBlockedByObstacle from their positions.
    Bool isViewBlockedByObstacle(const Object& object, const Object& otherObject);

    /// Whether the terrain (for a mobile attacker's weapon) or an obstacle cell on the line blocks the attack. Never for
    /// an attacker that needs no line of sight, or when the AI's switch is off. The attacker's and the victim's own
    /// cells, containers and slavers do not block; an attacker off the ground sees 3 cells past what it stands on.
    Bool isAttackViewBlockedByObstacle(const Object& attacker,
                                       const Coord3D& attackerPosition,
                                       const Object* victim,
                                       const Coord3D& victimPosition);

    /// Whether the segment between the nodes crosses a tall building (KINDOF_AIRCRAFT_PATH_AROUND) other than the
    /// ignored one. Then the three positions go around it (and nextNode moves out of it if it ended inside).
    Bool segmentIntersectsTallBuilding(const PathNode& currentNode,
                                       PathNode& nextNode,
                                       ObjectID ignoreBuilding,
                                       Coord3D& insertPosition1,
                                       Coord3D& insertPosition2,
                                       Coord3D& insertPosition3);

    /// Whether a tall building is within the circle around to. Then adjustTo is moved beside it (and beside a second
    /// one there).
    Bool circleClipsTallBuilding(const Coord3D& from,
                                 const Coord3D& to,
                                 Real circleRadius,
                                 ObjectID ignoreBuilding,
                                 Coord3D& adjustTo);

    /// Whether the unit (may be null) can move along the straight line: every cell valid for its surfaces and its
    /// footprint free of fixed units (of moving ones too when blocked), not pinched or too near the shore unless
    /// allowPinched.
    Bool isLinePassable(const Object* object,
                        LocomotorSurfaceTypeMask acceptableSurfaces,
                        PathfindLayerEnum layer,
                        const Coord3D& startWorld,
                        const Coord3D& endWorld,
                        Bool blocked,
                        Bool allowPinched);

    /// Whether a ship's straight line keeps its footprint off the shore (isTooNearShore on no cell of it); true at
    /// once for any other unit.
    Bool isLineClearOfShore(const Object* object,
                            LocomotorSurfaceTypeMask acceptableSurfaces,
                            PathfindLayerEnum layer,
                            const Coord3D& startWorld,
                            const Coord3D& endWorld);

    /// Whether a footprint of pathDiameter cells is clear (clearCellForDiameter) on every cell of the line.
    Bool isGroundPathPassable(Bool isCrusher,
                              const Coord3D& startWorld,
                              PathfindLayerEnum startLayer,
                              const Coord3D& endWorld,
                              Int pathDiameter);

  private:
    static ObjectID getSlaverID(const Object& object);
    static ObjectID getContainerID(const Object& object);
    /// The point radius away from the object, on the side of the line from -> to the object is on, square to the line.
    static void computeNormalRadialOffset(const Coord3D& from,
                                          Coord3D& insert,
                                          const Coord3D& to,
                                          const Object& object,
                                          Real radius);

    static Int segmentIntersectsBuildingCallback(Pathfinder* pathfinder,
                                                 PathfindCell* from,
                                                 PathfindCell* to,
                                                 Int toX,
                                                 Int toY,
                                                 void* userData);
    static Int lineBlockedByObstacleCallback(Pathfinder* pathfinder,
                                             PathfindCell* from,
                                             PathfindCell* to,
                                             Int toX,
                                             Int toY,
                                             void* userData);
    static Int attackBlockedByObstacleCallback(Pathfinder* pathfinder,
                                               PathfindCell* from,
                                               PathfindCell* to,
                                               Int toX,
                                               Int toY,
                                               void* userData);
    static Int linePassableCallback(Pathfinder* pathfinder,
                                    PathfindCell* from,
                                    PathfindCell* to,
                                    Int toX,
                                    Int toY,
                                    void* userData);
    static Int groundPathPassableCallback(Pathfinder* pathfinder,
                                          PathfindCell* from,
                                          PathfindCell* to,
                                          Int toX,
                                          Int toY,
                                          void* userData);

    Pathfinder& pathfinder;
};
