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

#include "GameLogic/Pathfinder/LineOfSightQueries.h"

#include "GameLogic/AI.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Module/BehaviorModule.h"
#include "GameLogic/Object.h"
#include "GameLogic/PartitionManager.h"
#include "GameLogic/Pathfinder/CellLineWalker.h"
#include "GameLogic/Pathfinder/PathNode.h"
#include "GameLogic/Pathfinder/TCheckMovementInfo.h"
#include "GameLogic/Weapon.h"

namespace {
    // What segmentIntersectsBuildingCallback looks for and what it found.
    struct SegmentIntersectsBuildingSearch {
        Object* tallBuilding = nullptr;
        ObjectID ignoredBuildingID = INVALID_ID;
    };

    // The two ends of the view lineBlockedByObstacleCallback checks.
    struct ViewBlockedSearch {
        const Object* object = nullptr;
        const Object* otherObject = nullptr;
    };

    // The attack attackBlockedByObstacleCallback checks: the victim and its cell may be absent.
    struct AttackBlockedSearch {
        const Object* attacker = nullptr;
        const Object* victim = nullptr;
        const PathfindCell* victimCell = nullptr;
        Int skipCount = 0;
    };

    // The unit and the movement rules linePassableCallback checks each cell against.
    struct LinePassableSearch {
        const Object* object = nullptr;
        LocomotorSurfaceTypeMask acceptableSurfaces = 0;
        Int radius = 0;
        Bool centerInCell = false;
        Bool blocked = false;
        Bool allowPinched = false;
    };

    // The footprint groundPathPassableCallback needs clear in each cell.
    struct GroundPathPassableSearch {
        Int diameter = 0;
        Bool crusher = false;
    };

    // The ship whose footprint shoreLineCallback keeps off the shore.
    struct ShoreLineSearch {
        const Object* object = nullptr;
        LocomotorSurfaceTypeMask acceptableSurfaces = 0;
        Int radius = 0;
    };

    Int shoreLineCallback(Pathfinder* pathfinder,
                          PathfindCell* /*from*/,
                          PathfindCell* to,
                          Int toX,
                          Int toY,
                          void* userData) {
        const ShoreLineSearch& shoreLine = *static_cast<const ShoreLineSearch*>(userData);
        if (to == nullptr) {
            return 1;
        }
        if (pathfinder
                ->isTooNearShore(shoreLine.object, shoreLine.acceptableSurfaces, shoreLine.radius, *to, toX, toY)) {
            return 1;
        }
        return 0;
    }
}

LineOfSightQueries::LineOfSightQueries(Pathfinder& pathfinder) : pathfinder(pathfinder) {}

ObjectID LineOfSightQueries::getSlaverID(const Object& object) {
    for (BehaviorModule** update = object.getBehaviorModules(); *update; ++update) {
        if (SlavedUpdateInterface* slavedUpdate = (*update)->getSlavedUpdateInterface()) {
            return slavedUpdate->getSlaverID();
        }
    }

    return INVALID_ID;
}

ObjectID LineOfSightQueries::getContainerID(const Object& object) {
    if (const Object* container = object.getContainedBy()) {
        return container->getID();
    }
    return INVALID_ID;
}

Int LineOfSightQueries::segmentIntersectsBuildingCallback(Pathfinder* /*pathfinder*/,
                                                          PathfindCell* /*from*/,
                                                          PathfindCell* to,
                                                          Int /*toX*/,
                                                          Int /*toY*/,
                                                          void* userData) {
    SegmentIntersectsBuildingSearch& search = *static_cast<SegmentIntersectsBuildingSearch*>(userData);

    if (to != nullptr && (to->getType() == PathfindCell::CELL_OBSTACLE)) {
        Object* obstacle = TheGameLogic->findObjectByID(to->getObstacleID());
        if (obstacle && obstacle->isKindOf(KINDOF_AIRCRAFT_PATH_AROUND)) {
            if (obstacle->getID() == search.ignoredBuildingID) {
                return 0;
            }
            search.tallBuilding = obstacle;
            return 1;
        }
    }

    return 0;  // keep going
}

Int LineOfSightQueries::lineBlockedByObstacleCallback(Pathfinder* /*pathfinder*/,
                                                      PathfindCell* /*from*/,
                                                      PathfindCell* to,
                                                      Int /*toX*/,
                                                      Int /*toY*/,
                                                      void* userData) {
    const ViewBlockedSearch& search = *static_cast<const ViewBlockedSearch*>(userData);

    if (to != nullptr && (to->getType() == PathfindCell::CELL_OBSTACLE)) {

        // we never block our own view!
        if (to->isObstaclePresent(search.object->getID())) {
            return 0;
        }

        // nor does the object we're trying to see!
        if (to->isObstaclePresent(search.otherObject->getID())) {
            return 0;
        }

        // if the obstacle is our container, ignore it as an obstacle.
        if (to->isObstaclePresent(getContainerID(*search.object))) {
            return 0;
        }

        // @todo: if the obstacle is otherObject's container, AND it's a "visible" container, ignore it.

        // if the obstacle is the item to which we are slaved, ignore it as an obstacle.
        if (to->isObstaclePresent(getSlaverID(*search.object))) {
            return 0;
        }

        // if the obstacle is the item to which otherObject is slaved, ignore it as an obstacle.
        if (to->isObstaclePresent(getSlaverID(*search.otherObject))) {
            return 0;
        }

        // if the obstacle is transparent, ignore it, since this callback is only used for line-of-sight. (srj)
        if (to->isObstacleTransparent()) {
            return 0;
        }

        return 1;  // bail early
    }

    return 0;  // keep going
}

Int LineOfSightQueries::attackBlockedByObstacleCallback(Pathfinder* /*pathfinder*/,
                                                        PathfindCell* /*from*/,
                                                        PathfindCell* to,
                                                        Int /*toX*/,
                                                        Int /*toY*/,
                                                        void* userData) {
    AttackBlockedSearch& search = *static_cast<AttackBlockedSearch*>(userData);

    if (search.skipCount > 0) {
        search.skipCount--;
        return 0;
    }
    if (to != nullptr && (to->getType() == PathfindCell::CELL_OBSTACLE)) {
        // we never block our own view!
        if (to->isObstaclePresent(search.attacker->getID())) {
            return 0;
        }

        if (search.victim) {
            // nor does the object we're trying to attack!
            if (to->isObstaclePresent(search.victim->getID())) {
                return 0;
            }
            // if the obstacle is the item to which the victim is slaved, ignore it as an obstacle.
            if (to->isObstaclePresent(getSlaverID(*search.victim))) {
                return 0;
            }
        }

        // if the obstacle is our container, ignore it as an obstacle.
        if (to->isObstaclePresent(getContainerID(*search.attacker))) {
            return 0;
        }

        // @todo: if the obstacle is the victim's container, AND it's a "visible" container, ignore it.

        // if the obstacle is the item to which we are slaved, ignore it as an obstacle.
        if (to->isObstaclePresent(getSlaverID(*search.attacker))) {
            return 0;
        }

        if (to->isObstacleTransparent()) {
            return 0;
        }
        //Kris: Added the check for victimCell because in China01 -- after the intro, NW of your
        //base is a cream colored building that lies in a negative coord. When you order units to
        //force attack it, it crashes.
        if (search.victimCell && to->isObstaclePresent(search.victimCell->getObstacleID())) {
            // Victim is inside the bounds of another object.  We don't let this block us,
            // as usually it is on the edge and it looks like we should be able to shoot it. jba.
            return 0;
        }
        return 1;  // bail early
    }

    return 0;  // keep going
}

//-----------------------------------------------------------------------------
Bool LineOfSightQueries::isViewBlockedByObstacle(const Object& object, const Object& otherObject) {
    ViewBlockedSearch search;
    search.object = &object;
    search.otherObject = &otherObject;
    if (otherObject.isSignificantlyAboveTerrain()) {
        return false;  // We don't check los to flying objects.  jba.
    }
#if 1
    return this->isAttackViewBlockedByObstacle(object, *object.getPosition(), &otherObject, *otherObject.getPosition());
#else
    PathfindLayerEnum layer = otherObject.getLayer();
    if (layer == LAYER_GROUND) {
        layer = object.getLayer();
    }
    Int result = CellLineWalker(this->pathfinder)
                     .iterateCellsAlongLine(*object.getPosition(),
                                            *otherObject.getPosition(),
                                            layer,
                                            lineBlockedByObstacleCallback,
                                            &search);
    return result != 0;
#endif
}

//-----------------------------------------------------------------------------
Bool LineOfSightQueries::isAttackViewBlockedByObstacle(const Object& attacker,
                                                       const Coord3D& attackerPosition,
                                                       const Object* victim,
                                                       const Coord3D& victimPosition) {
    //CRCDEBUG_LOG(("LineOfSightQueries::isAttackViewBlockedByObstacle() - attackerPosition is (%g,%g,%g) (%X,%X,%X)",
    //	attackerPosition.x, attackerPosition.y, attackerPosition.z,
    //	AS_INT(attackerPosition.x),AS_INT(attackerPosition.y),AS_INT(attackerPosition.z)));
    //CRCDEBUG_LOG(("LineOfSightQueries::isAttackViewBlockedByObstacle() - victimPosition is (%g,%g,%g) (%X,%X,%X)",
    //	victimPosition.x, victimPosition.y, victimPosition.z,
    //	AS_INT(victimPosition.x),AS_INT(victimPosition.y),AS_INT(victimPosition.z)));
    // Global switch to turn this off in case it doesn't work.
    if (!TheAI->getAiData()->m_attackUsesLineOfSight) {
        //CRCDEBUG_LOG(("LineOfSightQueries::isAttackViewBlockedByObstacle() 1"));
        return false;
    }

    // If the attacker doesn't need line of sight, isn't blocked.
    if (!attacker.isKindOf(KINDOF_ATTACK_NEEDS_LINE_OF_SIGHT)) {
        //CRCDEBUG_LOG(("LineOfSightQueries::isAttackViewBlockedByObstacle() 2"));
        return false;
    }

// srj sez: this is a good start at taking terrain into account for attacks, but findAttackPath needs to be smartened also
#define LOS_TERRAIN
#ifdef LOS_TERRAIN
    const Weapon* weapon = attacker.getCurrentWeapon();
    if (attacker.isKindOf(KINDOF_IMMOBILE)) {
        // Don't take terrain blockage into account, since we can't move around it. jba.
        weapon = nullptr;
    }
    if (weapon) {
#if !RETAIL_COMPATIBLE_CRC
        // TheSuperHackers @bugfix Stubbjax 23/08/2026 Don't consider the attack blocked if it is a contact weapon.
        // This allows weapons such as suicide bombs to be triggered if the unit is blocked by building geometry.
        if (weapon->isContactWeapon()) {
            return false;
        }
#endif

        Bool viewBlocked = false;
        if (victim) {
            viewBlocked = !weapon->isClearGoalFiringLineOfSightTerrain(&attacker, attackerPosition, victim);
        } else {
            viewBlocked = !weapon->isClearGoalFiringLineOfSightTerrain(&attacker, attackerPosition, victimPosition);
        }

        if (viewBlocked) {
            //CRCDEBUG_LOG(("LineOfSightQueries::isAttackViewBlockedByObstacle() 3"));
            return true;
        }
    }
#endif

    AttackBlockedSearch search;
    search.attacker = &attacker;
    search.victim = victim;
    PathfindLayerEnum layer = LAYER_GROUND;
    if (victim) {
        layer = victim->getLayer();
    }
    search.victimCell = this->pathfinder.getCell(layer, &victimPosition);

    search.skipCount = 0;
    if (attacker.getLayer() != LAYER_GROUND) {
        search.skipCount = 3;  /// srj -- someone wanna tell me what this magic number means?
        /// jba - Yes, it means that if someone is on a bridge, or rooftop, they can see
        ///      3 pathfind cells out of whatever they are standing on.
        /// srj -- awesome! thank you very much :-)
        if (layer == LAYER_GROUND) {
            layer = attacker.getLayer();
        }
    }

    Int result =
        CellLineWalker(this->pathfinder)
            .iterateCellsAlongLine(attackerPosition, victimPosition, layer, attackBlockedByObstacleCallback, &search);
    //CRCDEBUG_LOG(("LineOfSightQueries::isAttackViewBlockedByObstacle() 4"));
    return result != 0;
}

void LineOfSightQueries::computeNormalRadialOffset(const Coord3D& from,
                                                   Coord3D& insert,
                                                   const Coord3D& to,
                                                   const Object& object,
                                                   Real radius) {
    Real deltaX = to.x - from.x;
    Real deltaY = to.y - from.y;
    Coord3D objectPosition = *object.getPosition();

    Real objectDeltaX = objectPosition.x - from.x;
    Real objectDeltaY = objectPosition.y - from.y;

    Real crossProduct = deltaX * objectDeltaY - deltaY * objectDeltaX;

    Coord3D fromToNormal;
    fromToNormal.z = 0;
    if (crossProduct > 0) {
        fromToNormal.x = deltaY;
        fromToNormal.y = -deltaX;
    } else {
        fromToNormal.x = -deltaY;
        fromToNormal.y = deltaX;
    }
    fromToNormal.normalize();
    Real length = radius;
    insert = *object.getPosition();
    insert.x += fromToNormal.x * length;
    insert.y += fromToNormal.y * length;
}

//-----------------------------------------------------------------------------
Bool LineOfSightQueries::segmentIntersectsTallBuilding(const PathNode& currentNode,
                                                       PathNode& nextNode,
                                                       ObjectID ignoreBuilding,
                                                       Coord3D& insertPosition1,
                                                       Coord3D& insertPosition2,
                                                       Coord3D& insertPosition3) {
    SegmentIntersectsBuildingSearch search;
    search.tallBuilding = nullptr;
    search.ignoredBuildingID = ignoreBuilding;

    Coord3D fromPosition = *currentNode.getPosition();
    Coord3D toPosition = *nextNode.getPosition();

    for (Int attempt = 0; attempt < 2; attempt++) {
        Int result = CellLineWalker(this->pathfinder)
                         .iterateCellsAlongLine(fromPosition,
                                                toPosition,
                                                LAYER_GROUND,
                                                segmentIntersectsBuildingCallback,
                                                &search);
        if (result != 0 && search.tallBuilding) {
            // see if toPosition is inside the radius of the tall building.
            Coord3D buildingPosition = *search.tallBuilding->getPosition();
            Coord2D delta;
            Real radius = search.tallBuilding->getGeometryInfo().getBoundingCircleRadius() + 2 * PATHFIND_CELL_SIZE_F;
            delta.x = toPosition.x - buildingPosition.x;
            delta.y = toPosition.y - buildingPosition.y;
            if (delta.length() <= radius * 0.98) {
                if (delta.length() < 0.1) {
                    delta.x = 1;
                }
                delta.normalize();
                delta.x *= radius;
                delta.y *= radius;
                toPosition.x = buildingPosition.x + delta.x;
                toPosition.y = buildingPosition.y + delta.y;
                nextNode.setPosition(&toPosition);
                continue;
            }
            delta.x = fromPosition.x - buildingPosition.x;
            delta.y = fromPosition.y - buildingPosition.y;
            if (delta.length() <= radius * 0.98) {
                if (delta.length() < 0.1) {
                    delta.x = 1;
                }
                delta.normalize();
                delta.x *= radius;
                delta.y *= radius;
                fromPosition.x = buildingPosition.x + delta.x;
                fromPosition.y = buildingPosition.y + delta.y;
            }

            computeNormalRadialOffset(fromPosition, insertPosition2, toPosition, *search.tallBuilding, radius);
            computeNormalRadialOffset(fromPosition, insertPosition1, insertPosition2, *search.tallBuilding, radius);
            computeNormalRadialOffset(insertPosition2, insertPosition3, toPosition, *search.tallBuilding, radius);

            return true;
        }
    }

    return false;
}

//-----------------------------------------------------------------------------
Bool LineOfSightQueries::circleClipsTallBuilding(const Coord3D& from,
                                                 const Coord3D& to,
                                                 Real circleRadius,
                                                 ObjectID /*ignoreBuilding*/,
                                                 Coord3D& adjustTo) {
    PartitionFilterAcceptByKindOf filterKindof(MAKE_KINDOF_MASK(KINDOF_AIRCRAFT_PATH_AROUND), KINDOFMASK_NONE);
    PartitionFilter* filters[] = {&filterKindof, nullptr};
    Object* tallBuilding = ThePartitionManager->getClosestObject(&to, circleRadius, FROM_BOUNDINGSPHERE_2D, filters);
    if (tallBuilding) {
        Real radius = tallBuilding->getGeometryInfo().getBoundingCircleRadius() + 2 * PATHFIND_CELL_SIZE_F;
        computeNormalRadialOffset(from, adjustTo, to, *tallBuilding, circleRadius + radius);
        Object* otherTallBuilding =
            ThePartitionManager->getClosestObject(&adjustTo, circleRadius, FROM_BOUNDINGSPHERE_2D, filters);
        if (otherTallBuilding && otherTallBuilding != tallBuilding) {
            radius = otherTallBuilding->getGeometryInfo().getBoundingCircleRadius() + 2 * PATHFIND_CELL_SIZE_F;
            Coord3D adjustedTo = adjustTo;
            computeNormalRadialOffset(from, adjustTo, adjustedTo, *otherTallBuilding, circleRadius + radius);
        }
        return true;
    }
    return false;
}

//-----------------------------------------------------------------------------

Int LineOfSightQueries::linePassableCallback(Pathfinder* pathfinder,
                                             PathfindCell* from,
                                             PathfindCell* to,
                                             Int toX,
                                             Int toY,
                                             void* userData) {
    const LinePassableSearch& search = *static_cast<const LinePassableSearch*>(userData);

    Bool isCrusher = search.object ? search.object->getCrusherLevel() > 0 : false;
    TCheckMovementInfo info;
    info.cell.x = toX;
    info.cell.y = toY;
    info.layer = to->getLayer();
    info.centerInCell = search.centerInCell;
    info.radius = search.radius;
    info.considerTransient = search.blocked;
    info.acceptableSurfaces = search.acceptableSurfaces;
    if (!pathfinder->checkForMovement(search.object, info)) {
        return 1;  // bail out
    }

    if (info.allyFixedCount || info.enemyFixed) {
        return 1;  // bail out
    }

    if (!search.allowPinched && to->getPinched()) {
        return 1;  // bail out.
    }

    // A ship's straight line does not cut along the shore (isTooNearShore): the path
    // optimizer kept the A* path off the coast only to join its corners again along the beach.
    if (!search.allowPinched &&
        pathfinder->isTooNearShore(search.object, search.acceptableSurfaces, search.radius, *to, toX, toY)) {
        return 1;  // bail out.
    }

    if (from && to->getLayer() != LAYER_GROUND && from->getLayer() == to->getLayer()) {
        if (to->getType() == PathfindCell::CELL_CLEAR) {
            return 0;
        }
    }

    if (pathfinder->validMovementPosition(isCrusher, search.acceptableSurfaces, to, from) == false) {
        return 1;  // bail out
    }

    return 0;  // keep going
}

//-----------------------------------------------------------------------------

Int LineOfSightQueries::groundPathPassableCallback(Pathfinder* pathfinder,
                                                   PathfindCell* from,
                                                   PathfindCell* to,
                                                   Int toX,
                                                   Int toY,
                                                   void* userData) {
    const GroundPathPassableSearch& search = *static_cast<const GroundPathPassableSearch*>(userData);

    Int clearDiameter = pathfinder->clearCellForDiameter(search.crusher, toX, toY, to->getLayer(), search.diameter);
    if (clearDiameter == search.diameter) {
        return 0;  //  good to go.
    }
    if (from && to->getLayer() != LAYER_GROUND && from->getLayer() == to->getLayer()) {
        return 0;
    }

    return 1;  // failed.
}

//-----------------------------------------------------------------------------

/**
 * Given two world-space points, check the line of sight between them for any impassible cells.
 * Uses Bresenham line algorithm from www.gamedev.net.
 */
Bool LineOfSightQueries::isLinePassable(const Object* object,
                                        LocomotorSurfaceTypeMask acceptableSurfaces,
                                        PathfindLayerEnum layer,
                                        const Coord3D& startWorld,
                                        const Coord3D& endWorld,
                                        Bool blocked,
                                        Bool allowPinched) {
    LinePassableSearch search;
    search.object = object;
    search.acceptableSurfaces = acceptableSurfaces;
    this->pathfinder.getRadiusAndCenter(object, search.radius, search.centerInCell);
    search.blocked = blocked;
    search.allowPinched = allowPinched;

    Int result = CellLineWalker(this->pathfinder)
                     .iterateCellsAlongLine(startWorld, endWorld, layer, linePassableCallback, &search);
    return result == 0;
}

Bool LineOfSightQueries::isLineClearOfShore(const Object* object,
                                            LocomotorSurfaceTypeMask acceptableSurfaces,
                                            PathfindLayerEnum layer,
                                            const Coord3D& startWorld,
                                            const Coord3D& endWorld) {
    if (layer != LAYER_GROUND || (acceptableSurfaces & LOCOMOTORSURFACE_WATER) == 0 ||
        (acceptableSurfaces & (LOCOMOTORSURFACE_GROUND | LOCOMOTORSURFACE_AIR)) != 0) {
        return true;
    }
    ShoreLineSearch shoreLine;
    shoreLine.object = object;
    shoreLine.acceptableSurfaces = acceptableSurfaces;
    Bool centerInCell = false;
    this->pathfinder.getRadiusAndCenter(object, shoreLine.radius, centerInCell);
    if (shoreLine.radius <= 0) {
        return true;
    }
    return CellLineWalker(this->pathfinder)
               .iterateCellsAlongLine(startWorld, endWorld, layer, shoreLineCallback, &shoreLine) == 0;
}

//-----------------------------------------------------------------------------

/**
 * Given two world-space points, check the line of sight between them for any impassible cells.
 * Uses Bresenham line algorithm from www.gamedev.net.
 */
Bool LineOfSightQueries::isGroundPathPassable(Bool isCrusher,
                                              const Coord3D& startWorld,
                                              PathfindLayerEnum startLayer,
                                              const Coord3D& endWorld,
                                              Int pathDiameter) {
    GroundPathPassableSearch search;
    search.diameter = pathDiameter;
    search.crusher = isCrusher;

    Int result = CellLineWalker(this->pathfinder)
                     .iterateCellsAlongLine(startWorld, endWorld, startLayer, groundPathPassableCallback, &search);
    return result == 0;
}
