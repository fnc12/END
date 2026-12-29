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

#include <span>

// Whether a path exists between two places, moved out of Pathfinder (AIPathfind.cpp): the quick checks by the zones,
// the slow one by a full path search, and the broken bridge that joins two places once repaired. It holds only
// references, so callers make one where they ask.
class PathExistenceQueries {
  public:
    PathExistenceQueries(Pathfinder& pathfinder,
                         PathfindZoneManager& zoneManager,
                         std::span<PathfindLayer, LAYER_LAST + 1> layers,
                         PathfindServicesInterface& pathfindServices);

    Bool findBrokenBridge(const LocomotorSet& locomotorSet, const Coord3D* from, const Coord3D* to, ObjectID* bridgeID);

    Bool clientSafeQuickDoesPathExist(const LocomotorSet& locomotorSet, const Coord3D* from, const Coord3D* to);

    Bool clientSafeQuickDoesPathExistForUI(const LocomotorSet& locomotorSet, const Coord3D* from, const Coord3D* to);

    Bool quickDoesPathExistWithKnownZones(const LocomotorSet& locomotorSet, const Coord3D* from, const Coord3D* to);

    Bool slowDoesPathExist(Object* obj, const Coord3D* from, const Coord3D* to, ObjectID ignoreObject);

  private:
    Pathfinder& pathfinder;
    PathfindZoneManager& zoneManager;
    std::span<PathfindLayer, LAYER_LAST + 1> layers;
    PathfindServicesInterface& pathfindServices;
};
