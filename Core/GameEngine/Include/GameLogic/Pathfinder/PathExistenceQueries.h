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
#include "GameLogic/Pathfinder/TerrainLayerLookup.h"

#include <span>

// Whether a path exists between two places, moved out of Pathfinder (AIPathfind.cpp): the quick checks by the zones,
// the slow one by a full path search, and the broken bridge that joins two places once repaired. It holds only
// references, so callers make one where they ask:
// PathExistenceQueries(pathfinder, zoneManager, pathfindLayers, pathfindServices, terrainLayerLookup)
//     .clientSafeQuickDoesPathExist(...).
class PathExistenceQueries {
  public:
    /// The pathfinder's cells (its public accessors), its zones and layers, its path search (findPath), and the
    /// terrain layer of each place asked about.
    PathExistenceQueries(Pathfinder& pathfinder,
                         PathfindZoneManager& zoneManager,
                         std::span<PathfindLayer, LAYER_LAST + 1> pathfindLayers,
                         PathfindServicesInterface& pathfindServices,
                         TerrainLayerLookup& terrainLayerLookup);

    /// Whether a broken bridge would join from and to by land once repaired: then bridgeID is that bridge. False (and
    /// INVALID_ID) when the terrain joins them already or no broken bridge does.
    Bool findBrokenBridge(const LocomotorSet& locomotorSet, const Coord3D& from, const Coord3D& to, ObjectID& bridgeID);

    /// Whether the terrain and the structures let the locomotors go from one place to the other, by the zones (fast):
    /// never to a destination they cannot stand on or to a cliff. A structure at either end compares the terrain's
    /// zones; a start in a structure placed before the zones were calculated says yes. Units are not looked at.
    Bool clientSafeQuickDoesPathExist(const LocomotorSet& locomotorSet, const Coord3D& from, const Coord3D& to);

    /// The same for the UI, by the terrain's zones only: structures are left out (a visible one is obvious, a stealthed
    /// one must not show). Never to a cliff; yes while a zone is not calculated yet.
    Bool clientSafeQuickDoesPathExistForUI(const LocomotorSet& locomotorSet, const Coord3D& from, const Coord3D& to);

    /// The quick check for the logic's choice of a target (a hunt, a capture): a path only when the zones show it. A
    /// cell without a zone yet (a structure placed or removed in the last ZONE_UPDATE_FREQUENCY frames) shows nothing:
    /// no path, where clientSafeQuickDoesPathExistForUI says yes.
    Bool quickDoesPathExistWithKnownZones(const LocomotorSet& locomotorSet, const Coord3D& from, const Coord3D& to);

    /// Whether the unit finds a path (findPath: terrain, structures and units, slow), ignoring the given obstacle
    /// during the search. Never for an object without an AI.
    Bool slowDoesPathExist(Object& object, const Coord3D& from, const Coord3D& to, ObjectID ignoredObstacleID);

  private:
    Pathfinder& pathfinder;
    PathfindZoneManager& zoneManager;
    std::span<PathfindLayer, LAYER_LAST + 1> pathfindLayers;
    PathfindServicesInterface& pathfindServices;
    TerrainLayerLookup& terrainLayerLookup;
};
