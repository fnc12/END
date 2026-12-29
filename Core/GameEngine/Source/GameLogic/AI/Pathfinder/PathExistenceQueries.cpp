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

#include "GameLogic/Pathfinder/PathExistenceQueries.h"

#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Object.h"

PathExistenceQueries::PathExistenceQueries(Pathfinder& pathfinder,
                                           PathfindZoneManager& zoneManager,
                                           std::span<PathfindLayer, LAYER_LAST + 1> pathfindLayers,
                                           PathfindServicesInterface& pathfindServices,
                                           TerrainLayerLookup& terrainLayerLookup) :
    pathfinder(pathfinder), zoneManager(zoneManager), pathfindLayers(pathfindLayers),
    pathfindServices(pathfindServices), terrainLayerLookup(terrainLayerLookup) {}

/**
 * Does any broken bridge join from and to?
 * True means that if bridge BridgeID is repaired, there is a land path from to to..
 */
Bool PathExistenceQueries::findBrokenBridge(const LocomotorSet& locomotorSet,
                                            const Coord3D& from,
                                            const Coord3D& to,
                                            ObjectID& bridgeID) {
    // See if terrain or building is blocking the destination.
    PathfindLayerEnum destinationLayer = this->terrainLayerLookup.getLayerForDestination(to);
    PathfindLayerEnum fromLayer = this->terrainLayerLookup.getLayerForDestination(from);

    Int fromZone;
    Int toZone;
    bridgeID = INVALID_ID;

    PathfindCell* fromCell = this->pathfinder.getClippedCell(fromLayer, &from);
    PathfindCell* toCell = this->pathfinder.getClippedCell(destinationLayer, &to);
    fromZone = this->zoneManager.getEffectiveZone(locomotorSet.getValidSurfaces(), false, fromCell->getZone());
    toZone = this->zoneManager.getEffectiveZone(locomotorSet.getValidSurfaces(), false, toCell->getZone());
    fromZone = this->zoneManager.getEffectiveTerrainZone(fromZone);
    toZone = this->zoneManager.getEffectiveTerrainZone(toZone);
    fromZone = this->zoneManager.getEffectiveZone(locomotorSet.getValidSurfaces(), false, fromZone);
    toZone = this->zoneManager.getEffectiveZone(locomotorSet.getValidSurfaces(), false, toZone);

    // If the terrain is connected using this locomotor set, we can path somehow.
    if (fromZone == toZone) {
        // There is not terrain blocking the from & to.
        return false;
    }

    // Check broken bridges.
    for (PathfindLayer& pathfindLayer: this->pathfindLayers) {
        if (pathfindLayer.isDestroyed()) {
            if (pathfindLayer.connectsZones(&this->zoneManager, locomotorSet, fromZone, toZone)) {
                bridgeID = pathfindLayer.getBridgeID();
                return true;
            }
        }
    }
    return false;
}

/**
 * Does any path exist from 'from' to 'to' given the locomotor set
 * This is the quick check, only looks at whether the terrain is possible or
 * impossible to path over.  Doesn't take other units into account.
 * False means it is impossible to path.
 * True means it is possible given the terrain, but there may be units in the way.
 */
Bool PathExistenceQueries::clientSafeQuickDoesPathExist(const LocomotorSet& locomotorSet,
                                                        const Coord3D& from,
                                                        const Coord3D& to) {
    // See if terrain or building is blocking the destination.
    PathfindLayerEnum destinationLayer = this->terrainLayerLookup.getLayerForDestination(to);
    if (!this->pathfinder.validMovementPosition(false, destinationLayer, locomotorSet, &to)) {
        return false;
    }
    PathfindLayerEnum fromLayer = this->terrainLayerLookup.getLayerForDestination(from);
    Int fromZone;
    Int toZone;

    PathfindCell* fromCell = this->pathfinder.getClippedCell(fromLayer, &from);
    PathfindCell* toCell = this->pathfinder.getClippedCell(destinationLayer, &to);
    if (toCell->getType() == PathfindCell::CELL_CLIFF) {
        return false;  // No goals on cliffs.
    }
    Bool doingTerrainZone = false;
    fromZone = this->zoneManager.getEffectiveZone(locomotorSet.getValidSurfaces(), false, fromCell->getZone());

    if (fromCell->getType() == PathfindCell::CELL_OBSTACLE) {
        doingTerrainZone = true;
#if !(RTS_GENERALS && RETAIL_COMPATIBLE_PATHFINDING)
        if (fromZone == PathfindZoneManager::UNINITIALIZED_ZONE) {
            // We are in a building that just got placed, and zones haven't been updated yet. [8/8/2003]
            // It is better to return a false positive than a false negative. jba.
            return true;
        }
#endif
    }
    toZone = this->zoneManager.getEffectiveZone(locomotorSet.getValidSurfaces(), false, toCell->getZone());
    if (toCell->getType() == PathfindCell::CELL_OBSTACLE) {
        doingTerrainZone = true;
    }
    if (doingTerrainZone) {
        fromZone = fromCell->getZone();
        fromZone = this->zoneManager.getEffectiveTerrainZone(fromZone);
        fromZone = this->zoneManager.getEffectiveZone(locomotorSet.getValidSurfaces(), false, fromZone);
        fromZone = this->zoneManager.getEffectiveTerrainZone(fromZone);
        toZone = toCell->getZone();
        toZone = this->zoneManager.getEffectiveTerrainZone(toZone);
        toZone = this->zoneManager.getEffectiveZone(locomotorSet.getValidSurfaces(), false, toZone);
        toZone = this->zoneManager.getEffectiveTerrainZone(toZone);
    }
    // If the terrain is connected using this locomotor set, we can path somehow.
    if (fromZone == toZone) {
        // There is not terrain blocking the from & to.
        return true;
    }
    return false;  // no path exists
}

/**
 * Does any path exist from 'from' to 'to' given the locomotor set
 * This is the quick check, only looks at whether the terrain is possible or
 * impossible to path over.  Doesn't take other units into account.
 * False means it is impossible to path.
 * True means it is possible given the terrain, but there may be units in the way.
 */
Bool PathExistenceQueries::clientSafeQuickDoesPathExistForUI(const LocomotorSet& locomotorSet,
                                                             const Coord3D& from,
                                                             const Coord3D& to) {
    // See if terrain or building is blocking the destination.
    PathfindLayerEnum destinationLayer = this->terrainLayerLookup.getLayerForDestination(to);
    PathfindLayerEnum fromLayer = this->terrainLayerLookup.getLayerForDestination(from);
    Int fromZone;
    Int toZone;

    PathfindCell* fromCell = this->pathfinder.getClippedCell(fromLayer, &from);
    PathfindCell* toCell = this->pathfinder.getClippedCell(destinationLayer, &to);
    if (toCell->getType() == PathfindCell::CELL_CLIFF) {
        return false;  // No goals on cliffs.
    }

    fromZone = this->zoneManager.getEffectiveZone(locomotorSet.getValidSurfaces(), false, fromCell->getZone());
    toZone = this->zoneManager.getEffectiveZone(locomotorSet.getValidSurfaces(), false, toCell->getZone());

    if (fromZone == PathfindZoneManager::UNINITIALIZED_ZONE || toZone == PathfindZoneManager::UNINITIALIZED_ZONE) {
        // We are in a building that just got placed, and zones haven't been updated yet. [8/8/2003]
        // It is better to return a false positive than a false negative. jba.
        return true;
    }
    /* Do the effective terrain zone.  This feedback is for the ui, so we won't take structures into account,
		because if they are visible it will be obvious, and if they are stealthed they should be invisible to the
		pathing as well. jba. */
    fromZone = fromCell->getZone();
    fromZone = this->zoneManager.getEffectiveTerrainZone(fromZone);
    fromZone = this->zoneManager.getEffectiveZone(locomotorSet.getValidSurfaces(), false, fromZone);
    fromZone = this->zoneManager.getEffectiveTerrainZone(fromZone);
    toZone = toCell->getZone();
    toZone = this->zoneManager.getEffectiveTerrainZone(toZone);
    toZone = this->zoneManager.getEffectiveZone(locomotorSet.getValidSurfaces(), false, toZone);
    toZone = this->zoneManager.getEffectiveTerrainZone(toZone);

    if (fromZone == PathfindZoneManager::UNINITIALIZED_ZONE) {
        // We are in a building that just got placed, and zones haven't been updated yet. [8/8/2003]
        // It is better to return a false positive than a false negative. jba.
        return true;
    }
    // If the terrain is connected using this locomotor set, we can path somehow.
    if (fromZone == toZone) {
        // There is not terrain blocking the from & to.
        return true;
    }
    return false;  // no path exists
}

Bool PathExistenceQueries::quickDoesPathExistWithKnownZones(const LocomotorSet& locomotorSet,
                                                            const Coord3D& from,
                                                            const Coord3D& to) {
    const PathfindCell* fromCell =
        this->pathfinder.getClippedCell(this->terrainLayerLookup.getLayerForDestination(from), &from);
    const PathfindCell* toCell =
        this->pathfinder.getClippedCell(this->terrainLayerLookup.getLayerForDestination(to), &to);
    if (fromCell->getZone() == PathfindZoneManager::UNINITIALIZED_ZONE ||
        toCell->getZone() == PathfindZoneManager::UNINITIALIZED_ZONE) {
        return false;
    }
    return this->clientSafeQuickDoesPathExistForUI(locomotorSet, from, to);
}

/**
 * Does any path exist from 'from' to 'to' given the locomotor set
 * This is the careful check, looks at whether the terrain, buildings and units are possible or
 * impossible to path over.  Takes other units into account.
 * False means it is impossible to path.
 * True means it is possible to path.
 */
Bool PathExistenceQueries::slowDoesPathExist(Object& object,
                                             const Coord3D& from,
                                             const Coord3D& to,
                                             ObjectID ignoredObstacleID) {
    AIUpdateInterface* aiUpdateInterface = object.getAI();
    if (aiUpdateInterface == nullptr) {
        return false;
    }
    const LocomotorSet& locomotorSet = aiUpdateInterface->getLocomotorSet();
    this->pathfinder.setIgnoreObstacleID(ignoredObstacleID);
    Path* path = this->pathfindServices.findPath(&object, locomotorSet, &from, &to);
    this->pathfinder.setIgnoreObstacleID(INVALID_ID);
    Bool found = (path != nullptr);

    deleteInstance(path);
    path = nullptr;

    return found;
}
