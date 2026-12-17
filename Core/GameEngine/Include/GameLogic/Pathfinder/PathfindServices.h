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

class LocomotorSet;
class Object;
class Path;
class Weapon;

// END @refactor fnc12 17/12/2026 Moved out of AIPathfind.h (one type per file) and renamed from
// PathfindServicesInterface: the interface is PathfindServices, Pathfinder implements it.
/**
 * The pathfinding services interface provides access to the 3 expensive path find calls:
 * findPath, findClosestPath, and findAttackPath.
 * It is only available to units when their ai interface doPathfind method is called.
 * This allows the pathfinder to spread out the pathfinding over a number of frames
 * when a lot of units are trying to pathfind all at the same time.
 */
class PathfindServices {
  public:
    virtual Path* findPath(Object* obj,
                           const LocomotorSet& locomotorSet,
                           const Coord3D* from,
                           const Coord3D* to) = 0;  ///< Find a short, valid path between given locations
    /** Find a short, valid path to a location NEAR the to location.
		This succeeds when the destination is unreachable (like inside a building).
		If the destination is unreachable, it will adjust the to point.  */
    virtual Path* findClosestPath(Object* obj,
                                  const LocomotorSet& locomotorSet,
                                  const Coord3D* from,
                                  Coord3D* to,
                                  Bool blocked,
                                  Real pathCostMultiplier,
                                  Bool moveAllies) = 0;

    /** Find a short, valid path to a location that obj can attack victim from.  */
    virtual Path* findAttackPath(const Object* obj,
                                 const LocomotorSet& locomotorSet,
                                 const Coord3D* from,
                                 const Object* victim,
                                 const Coord3D* victimPos,
                                 const Weapon* weapon) = 0;

    /** Patch to the exiting path from the current position, either because we became blocked,
  or because we had to move off the path to avoid other units. */
    virtual Path* patchPath(const Object* obj, const LocomotorSet& locomotorSet, Path* originalPath, Bool blocked) = 0;

    /** Find a short, valid path to a location that is away from the repulsors.  */
    virtual Path* findSafePath(const Object* obj,
                               const LocomotorSet& locomotorSet,
                               const Coord3D* from,
                               const Coord3D* repulsorPos1,
                               const Coord3D* repulsorPos2,
                               Real repulsorRadius) = 0;
};
