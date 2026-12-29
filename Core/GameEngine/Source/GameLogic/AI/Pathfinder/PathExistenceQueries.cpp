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
#include "GameLogic/TerrainLogic.h"

PathExistenceQueries::PathExistenceQueries(Pathfinder& pathfinder,
                                           PathfindZoneManager& zoneManager,
                                           std::span<PathfindLayer, LAYER_LAST + 1> layers,
                                           PathfindServicesInterface& pathfindServices) :
    pathfinder(pathfinder), zoneManager(zoneManager), layers(layers), pathfindServices(pathfindServices) {}

/**
 * Does any broken bridge join from and to?
 * True means that if bridge BridgeID is repaired, there is a land path from to to..
 */
Bool PathExistenceQueries::findBrokenBridge(const LocomotorSet& locoSet,
                                  const Coord3D* from,
                                  const Coord3D* to,
                                  ObjectID* bridgeID) {
    // See if terrain or building is blocking the destination.
    PathfindLayerEnum destinationLayer = TheTerrainLogic->getLayerForDestination(to);
    PathfindLayerEnum fromLayer = TheTerrainLogic->getLayerForDestination(from);

    Int zone1, zone2;
    *bridgeID = INVALID_ID;

    PathfindCell* parentCell = this->pathfinder.getClippedCell(fromLayer, from);
    PathfindCell* goalCell = this->pathfinder.getClippedCell(destinationLayer, to);
    zone1 = this->zoneManager.getEffectiveZone(locoSet.getValidSurfaces(), false, parentCell->getZone());
    zone2 = this->zoneManager.getEffectiveZone(locoSet.getValidSurfaces(), false, goalCell->getZone());
    zone1 = this->zoneManager.getEffectiveTerrainZone(zone1);
    zone2 = this->zoneManager.getEffectiveTerrainZone(zone2);
    zone1 = this->zoneManager.getEffectiveZone(locoSet.getValidSurfaces(), false, zone1);
    zone2 = this->zoneManager.getEffectiveZone(locoSet.getValidSurfaces(), false, zone2);

    // If the terrain is connected using this locomotor set, we can path somehow.
    if (zone1 == zone2) {
        // There is not terrain blocking the from & to.
        return false;
    }

    // Check broken bridges.
    Int i;
    for (i = 0; i <= LAYER_LAST; i++) {
        if (this->layers[i].isDestroyed()) {
            if (this->layers[i].connectsZones(&this->zoneManager, locoSet, zone1, zone2)) {
                *bridgeID = this->layers[i].getBridgeID();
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
                                              const Coord3D* from,
                                              const Coord3D* to) {
    // See if terrain or building is blocking the destination.
    PathfindLayerEnum destinationLayer = TheTerrainLogic->getLayerForDestination(to);
    if (!this->pathfinder.validMovementPosition(false, destinationLayer, locomotorSet, to)) {
        return false;
    }
    PathfindLayerEnum fromLayer = TheTerrainLogic->getLayerForDestination(from);
    Int zone1, zone2;

    PathfindCell* parentCell = this->pathfinder.getClippedCell(fromLayer, from);
    PathfindCell* goalCell = this->pathfinder.getClippedCell(destinationLayer, to);
    if (goalCell->getType() == PathfindCell::CELL_CLIFF) {
        return false;  // No goals on cliffs.
    }
    Bool doingTerrainZone = false;
    zone1 = this->zoneManager.getEffectiveZone(locomotorSet.getValidSurfaces(), false, parentCell->getZone());

    if (parentCell->getType() == PathfindCell::CELL_OBSTACLE) {
        doingTerrainZone = true;
#if !(RTS_GENERALS && RETAIL_COMPATIBLE_PATHFINDING)
        if (zone1 == PathfindZoneManager::UNINITIALIZED_ZONE) {
            // We are in a building that just got placed, and zones haven't been updated yet. [8/8/2003]
            // It is better to return a false positive than a false negative. jba.
            return true;
        }
#endif
    }
    zone2 = this->zoneManager.getEffectiveZone(locomotorSet.getValidSurfaces(), false, goalCell->getZone());
    if (goalCell->getType() == PathfindCell::CELL_OBSTACLE) {
        doingTerrainZone = true;
    }
    if (doingTerrainZone) {
        zone1 = parentCell->getZone();
        zone1 = this->zoneManager.getEffectiveTerrainZone(zone1);
        zone1 = this->zoneManager.getEffectiveZone(locomotorSet.getValidSurfaces(), false, zone1);
        zone1 = this->zoneManager.getEffectiveTerrainZone(zone1);
        zone2 = goalCell->getZone();
        zone2 = this->zoneManager.getEffectiveTerrainZone(zone2);
        zone2 = this->zoneManager.getEffectiveZone(locomotorSet.getValidSurfaces(), false, zone2);
        zone2 = this->zoneManager.getEffectiveTerrainZone(zone2);
    }
    // If the terrain is connected using this locomotor set, we can path somehow.
    if (zone1 == zone2) {
        // There is not terrain blocking the from & to.
        return true;
    }
    return FALSE;  // no path exists
}

/**
 * Does any path exist from 'from' to 'to' given the locomotor set
 * This is the quick check, only looks at whether the terrain is possible or
 * impossible to path over.  Doesn't take other units into account.
 * False means it is impossible to path.
 * True means it is possible given the terrain, but there may be units in the way.
 */
Bool PathExistenceQueries::clientSafeQuickDoesPathExistForUI(const LocomotorSet& locomotorSet,
                                                   const Coord3D* from,
                                                   const Coord3D* to) {
    // See if terrain or building is blocking the destination.
    PathfindLayerEnum destinationLayer = TheTerrainLogic->getLayerForDestination(to);
    PathfindLayerEnum fromLayer = TheTerrainLogic->getLayerForDestination(from);
    Int zone1, zone2;

    PathfindCell* parentCell = this->pathfinder.getClippedCell(fromLayer, from);
    PathfindCell* goalCell = this->pathfinder.getClippedCell(destinationLayer, to);
    if (goalCell->getType() == PathfindCell::CELL_CLIFF) {
        return false;  // No goals on cliffs.
    }

    zone1 = this->zoneManager.getEffectiveZone(locomotorSet.getValidSurfaces(), false, parentCell->getZone());
    zone2 = this->zoneManager.getEffectiveZone(locomotorSet.getValidSurfaces(), false, goalCell->getZone());

    if (zone1 == PathfindZoneManager::UNINITIALIZED_ZONE || zone2 == PathfindZoneManager::UNINITIALIZED_ZONE) {
        // We are in a building that just got placed, and zones haven't been updated yet. [8/8/2003]
        // It is better to return a false positive than a false negative. jba.
        return true;
    }
    /* Do the effective terrain zone.  This feedback is for the ui, so we won't take structures into account,
		because if they are visible it will be obvious, and if they are stealthed they should be invisible to the
		pathing as well. jba. */
    zone1 = parentCell->getZone();
    zone1 = this->zoneManager.getEffectiveTerrainZone(zone1);
    zone1 = this->zoneManager.getEffectiveZone(locomotorSet.getValidSurfaces(), false, zone1);
    zone1 = this->zoneManager.getEffectiveTerrainZone(zone1);
    zone2 = goalCell->getZone();
    zone2 = this->zoneManager.getEffectiveTerrainZone(zone2);
    zone2 = this->zoneManager.getEffectiveZone(locomotorSet.getValidSurfaces(), false, zone2);
    zone2 = this->zoneManager.getEffectiveTerrainZone(zone2);

    if (zone1 == PathfindZoneManager::UNINITIALIZED_ZONE) {
        // We are in a building that just got placed, and zones haven't been updated yet. [8/8/2003]
        // It is better to return a false positive than a false negative. jba.
        return true;
    }
    // If the terrain is connected using this locomotor set, we can path somehow.
    if (zone1 == zone2) {
        // There is not terrain blocking the from & to.
        return true;
    }
    return FALSE;  // no path exists
}

Bool PathExistenceQueries::quickDoesPathExistWithKnownZones(const LocomotorSet& locomotorSet,
                                                  const Coord3D* from,
                                                  const Coord3D* to) {
    const PathfindCell* fromCell = this->pathfinder.getClippedCell(TheTerrainLogic->getLayerForDestination(from), from);
    const PathfindCell* toCell = this->pathfinder.getClippedCell(TheTerrainLogic->getLayerForDestination(to), to);
    if (fromCell->getZone() == PathfindZoneManager::UNINITIALIZED_ZONE ||
        toCell->getZone() == PathfindZoneManager::UNINITIALIZED_ZONE) {
        return false;
    }
    return clientSafeQuickDoesPathExistForUI(locomotorSet, from, to);
}

/**
 * Does any path exist from 'from' to 'to' given the locomotor set
 * This is the careful check, looks at whether the terrain, buildings and units are possible or
 * impossible to path over.  Takes other units into account.
 * False means it is impossible to path.
 * True means it is possible to path.
 */
Bool PathExistenceQueries::slowDoesPathExist(Object* obj, const Coord3D* from, const Coord3D* to, ObjectID ignoreObject) {
    AIUpdateInterface* ai = obj->getAI();
    if (ai == nullptr) {
        return false;
    }
    const LocomotorSet& locoSet = ai->getLocomotorSet();
    this->pathfinder.setIgnoreObstacleID(ignoreObject);
    Path* path = this->pathfindServices.findPath(obj, locoSet, from, to);
    this->pathfinder.setIgnoreObstacleID(INVALID_ID);
    Bool found = (path != nullptr);

    deleteInstance(path);
    path = nullptr;

    return found;
}
