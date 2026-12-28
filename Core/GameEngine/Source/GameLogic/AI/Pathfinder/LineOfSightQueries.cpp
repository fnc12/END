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

LineOfSightQueries::LineOfSightQueries(Pathfinder& pathfinder) : pathfinder(pathfinder) {}

//-----------------------------------------------------------------------------

static ObjectID getSlaverID(const Object* o) {
    for (BehaviorModule** update = o->getBehaviorModules(); *update; ++update) {
        SlavedUpdateInterface* sdu = (*update)->getSlavedUpdateInterface();
        if (sdu != nullptr) {
            return sdu->getSlaverID();
        }
    }

    return INVALID_ID;
}

static ObjectID getContainerID(const Object* o) {
    const Object* container = o ? o->getContainedBy() : nullptr;
    return container ? container->getID() : INVALID_ID;
}

struct segmentIntersectsStruct {
    Object* theTallBuilding;
    ObjectID ignoreBuilding;
};

/*static*/ Int LineOfSightQueries::segmentIntersectsBuildingCallback(Pathfinder* pathfinder,
                                                             PathfindCell* from,
                                                             PathfindCell* to,
                                                             Int to_x,
                                                             Int to_y,
                                                             void* userData) {
    segmentIntersectsStruct* d = (segmentIntersectsStruct*)userData;

    if (to != nullptr && (to->getType() == PathfindCell::CELL_OBSTACLE)) {
        Object* obj = TheGameLogic->findObjectByID(to->getObstacleID());
        if (obj && obj->isKindOf(KINDOF_AIRCRAFT_PATH_AROUND)) {
            if (obj->getID() == d->ignoreBuilding) {
                return 0;
            }
            d->theTallBuilding = obj;
            return 1;
        }
    }

    return 0;  // keep going
}

struct ViewBlockedStruct {
    const Object* obj;
    const Object* objOther;
};

/*static*/ Int LineOfSightQueries::lineBlockedByObstacleCallback(Pathfinder* pathfinder,
                                                         PathfindCell* from,
                                                         PathfindCell* to,
                                                         Int to_x,
                                                         Int to_y,
                                                         void* userData) {
    const ViewBlockedStruct* d = (const ViewBlockedStruct*)userData;

    if (to != nullptr && (to->getType() == PathfindCell::CELL_OBSTACLE)) {

        // we never block our own view!
        if (to->isObstaclePresent(d->obj->getID())) {
            return 0;
        }

        // nor does the object we're trying to see!
        if (to->isObstaclePresent(d->objOther->getID())) {
            return 0;
        }

        // if the obstacle is our container, ignore it as an obstacle.
        if (to->isObstaclePresent(getContainerID(d->obj))) {
            return 0;
        }

        // @todo: if the obstacle is objOther's container, AND it's a "visible" container, ignore it.

        // if the obstacle is the item to which we are slaved, ignore it as an obstacle.
        if (to->isObstaclePresent(getSlaverID(d->obj))) {
            return 0;
        }

        // if the obstacle is the item to which objOther is slaved, ignore it as an obstacle.
        if (to->isObstaclePresent(getSlaverID(d->objOther))) {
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

struct ViewAttackBlockedStruct {
    const Object* obj;
    const Object* victim;
    const PathfindCell* victimCell;
    Int skipCount;
};

/*static*/ Int LineOfSightQueries::attackBlockedByObstacleCallback(Pathfinder* pathfinder,
                                                           PathfindCell* from,
                                                           PathfindCell* to,
                                                           Int to_x,
                                                           Int to_y,
                                                           void* userData) {
    ViewAttackBlockedStruct* d = (ViewAttackBlockedStruct*)userData;

    if (d->skipCount > 0) {
        d->skipCount--;
        return 0;
    }
    if (to != nullptr && (to->getType() == PathfindCell::CELL_OBSTACLE)) {
        // we never block our own view!
        if (to->isObstaclePresent(d->obj->getID())) {
            return 0;
        }

        if (d->victim) {
            // nor does the object we're trying to attack!
            if (to->isObstaclePresent(d->victim->getID())) {
                return 0;
            }
            // if the obstacle is the item to which objOther is slaved, ignore it as an obstacle.
            if (to->isObstaclePresent(getSlaverID(d->victim))) {
                return 0;
            }
        }

        // if the obstacle is our container, ignore it as an obstacle.
        if (to->isObstaclePresent(getContainerID(d->obj))) {
            return 0;
        }

        // @todo: if the obstacle is objOther's container, AND it's a "visible" container, ignore it.

        // if the obstacle is the item to which we are slaved, ignore it as an obstacle.
        if (to->isObstaclePresent(getSlaverID(d->obj))) {
            return 0;
        }

        if (to->isObstacleTransparent()) {
            return 0;
        }
        //Kris: Added the check for victimCell because in China01 -- after the intro, NW of your
        //base is a cream colored building that lies in a negative coord. When you order units to
        //force attack it, it crashes.
        if (d->victimCell && to->isObstaclePresent(d->victimCell->getObstacleID())) {
            // Victim is inside the bounds of another object.  We don't let this block us,
            // as usually it is on the edge and it looks like we should be able to shoot it. jba.
            return 0;
        }
        return 1;  // bail early
    }

    return 0;  // keep going
}

//-----------------------------------------------------------------------------
Bool LineOfSightQueries::isViewBlockedByObstacle(const Object* obj, const Object* objOther) {
    ViewBlockedStruct info;
    info.obj = obj;
    info.objOther = objOther;
    if (objOther && objOther->isSignificantlyAboveTerrain()) {
        return false;  // We don't check los to flying objects.  jba.
    }
#if 1
    return isAttackViewBlockedByObstacle(obj, *obj->getPosition(), objOther, *objOther->getPosition());
#else
    PathfindLayerEnum layer = objOther->getLayer();
    if (layer == LAYER_GROUND) {
        layer = obj->getLayer();
    }
    Int ret = CellLineWalker(this->pathfinder).iterateCellsAlongLine(*obj->getPosition(),
                                    *objOther->getPosition(),
                                    layer,
                                    lineBlockedByObstacleCallback,
                                    &info);
    return ret != 0;
#endif
}

//-----------------------------------------------------------------------------
Bool LineOfSightQueries::isAttackViewBlockedByObstacle(const Object* attacker,
                                               const Coord3D& attackerPos,
                                               const Object* victim,
                                               const Coord3D& victimPos) {
    //CRCDEBUG_LOG(("Pathfinder::isAttackViewBlockedByObstacle() - attackerPos is (%g,%g,%g) (%X,%X,%X)",
    //	attackerPos.x, attackerPos.y, attackerPos.z,
    //	AS_INT(attackerPos.x),AS_INT(attackerPos.y),AS_INT(attackerPos.z)));
    //CRCDEBUG_LOG(("Pathfinder::isAttackViewBlockedByObstacle() - victimPos is (%g,%g,%g) (%X,%X,%X)",
    //	victimPos.x, victimPos.y, victimPos.z,
    //	AS_INT(victimPos.x),AS_INT(victimPos.y),AS_INT(victimPos.z)));
    // Global switch to turn this off in case it doesn't work.
    if (!TheAI->getAiData()->m_attackUsesLineOfSight) {
        //CRCDEBUG_LOG(("Pathfinder::isAttackViewBlockedByObstacle() 1"));
        return false;
    }

    // If the attacker doesn't need line of sight, isn't blocked.
    if (!attacker->isKindOf(KINDOF_ATTACK_NEEDS_LINE_OF_SIGHT)) {
        //CRCDEBUG_LOG(("Pathfinder::isAttackViewBlockedByObstacle() 2"));
        return false;
    }

// srj sez: this is a good start at taking terrain into account for attacks, but findAttackPath needs to be smartened also
#define LOS_TERRAIN
#ifdef LOS_TERRAIN
    const Weapon* w = attacker->getCurrentWeapon();
    if (attacker->isKindOf(KINDOF_IMMOBILE)) {
        // Don't take terrain blockage into account, since we can't move around it. jba.
        w = nullptr;
    }
    if (w) {
#if !RETAIL_COMPATIBLE_CRC
        // TheSuperHackers @bugfix Stubbjax 23/08/2026 Don't consider the attack blocked if it is a contact weapon.
        // This allows weapons such as suicide bombs to be triggered if the unit is blocked by building geometry.
        if (w->isContactWeapon()) {
            return false;
        }
#endif

        Bool viewBlocked;
        if (victim) {
            viewBlocked = !w->isClearGoalFiringLineOfSightTerrain(attacker, attackerPos, victim);
        } else {
            viewBlocked = !w->isClearGoalFiringLineOfSightTerrain(attacker, attackerPos, victimPos);
        }

        if (viewBlocked) {
            //CRCDEBUG_LOG(("Pathfinder::isAttackViewBlockedByObstacle() 3"));
            return true;
        }
    }
#endif

    ViewAttackBlockedStruct info;
    info.obj = attacker;
    info.victim = victim;
    PathfindLayerEnum layer = LAYER_GROUND;
    if (victim) {
        layer = victim->getLayer();
    }
    info.victimCell = this->pathfinder.getCell(layer, &victimPos);

    info.skipCount = 0;
    if (attacker->getLayer() != LAYER_GROUND) {
        info.skipCount = 3;  /// srj -- someone wanna tell me what this magic number means?
        /// jba - Yes, it means that if someone is on a bridge, or rooftop, they can see
        ///      3 pathfind cells out of whatever they are standing on.
        /// srj -- awesome! thank you very much :-)
        if (layer == LAYER_GROUND) {
            layer = attacker->getLayer();
        }
    }

    Int ret = CellLineWalker(this->pathfinder).iterateCellsAlongLine(attackerPos, victimPos, layer, attackBlockedByObstacleCallback, &info);
    //CRCDEBUG_LOG(("Pathfinder::isAttackViewBlockedByObstacle() 4"));
    return ret != 0;
}

static void
computeNormalRadialOffset(const Coord3D& from, Coord3D& insert, const Coord3D& to, Object* obj, Real radius) {
    Real crossProduct;
    Real dx = to.x - from.x;
    Real dy = to.y - from.y;
    Coord3D objPos = *obj->getPosition();

    Real objDx = objPos.x - from.x;
    Real objDy = objPos.y - from.y;

    crossProduct = dx * objDy - dy * objDx;

    Coord3D fromToNormal;
    fromToNormal.z = 0;
    if (crossProduct > 0) {
        fromToNormal.x = dy;
        fromToNormal.y = -dx;
    } else {
        fromToNormal.x = -dy;
        fromToNormal.y = dx;
    }
    fromToNormal.normalize();
    Real length = radius;
    insert = *obj->getPosition();
    insert.x += fromToNormal.x * length;
    insert.y += fromToNormal.y * length;
}

//-----------------------------------------------------------------------------
Bool LineOfSightQueries::segmentIntersectsTallBuilding(const PathNode* curNode,
                                               PathNode* nextNode,
                                               ObjectID ignoreBuilding,
                                               Coord3D* insertPos1,
                                               Coord3D* insertPos2,
                                               Coord3D* insertPos3) {
    segmentIntersectsStruct info;
    info.theTallBuilding = nullptr;
    info.ignoreBuilding = ignoreBuilding;

    Coord3D fromPos = *curNode->getPosition();
    Coord3D toPos = *nextNode->getPosition();

    Int i;
    for (i = 0; i < 2; i++) {
        Int ret = CellLineWalker(this->pathfinder).iterateCellsAlongLine(fromPos, toPos, LAYER_GROUND, segmentIntersectsBuildingCallback, &info);
        if (ret != 0 && info.theTallBuilding) {
            // see if toPos is inside the radius of the tall building.
            Coord3D bldgPos = *info.theTallBuilding->getPosition();
            Coord2D delta;
            Real radius = info.theTallBuilding->getGeometryInfo().getBoundingCircleRadius() + 2 * PATHFIND_CELL_SIZE_F;
            delta.x = toPos.x - bldgPos.x;
            delta.y = toPos.y - bldgPos.y;
            if (delta.length() <= radius * 0.98) {
                if (delta.length() < 0.1) {
                    delta.x = 1;
                }
                delta.normalize();
                delta.x *= radius;
                delta.y *= radius;
                toPos.x = bldgPos.x + delta.x;
                toPos.y = bldgPos.y + delta.y;
                nextNode->setPosition(&toPos);
                continue;
            }
            delta.x = fromPos.x - bldgPos.x;
            delta.y = fromPos.y - bldgPos.y;
            if (delta.length() <= radius * 0.98) {
                if (delta.length() < 0.1) {
                    delta.x = 1;
                }
                delta.normalize();
                delta.x *= radius;
                delta.y *= radius;
                fromPos.x = bldgPos.x + delta.x;
                fromPos.y = bldgPos.y + delta.y;
            }

            computeNormalRadialOffset(fromPos, *insertPos2, toPos, info.theTallBuilding, radius);
            computeNormalRadialOffset(fromPos, *insertPos1, *insertPos2, info.theTallBuilding, radius);
            computeNormalRadialOffset(*insertPos2, *insertPos3, toPos, info.theTallBuilding, radius);

            return true;
        }
    }

    return false;
}

//-----------------------------------------------------------------------------
Bool LineOfSightQueries::circleClipsTallBuilding(const Coord3D* from,
                                         const Coord3D* to,
                                         Real circleRadius,
                                         ObjectID ignoreBuilding,
                                         Coord3D* adjustTo) {
    PartitionFilterAcceptByKindOf filterKindof(MAKE_KINDOF_MASK(KINDOF_AIRCRAFT_PATH_AROUND), KINDOFMASK_NONE);
    PartitionFilter* filters[] = {&filterKindof, nullptr};
    Object* tallBuilding = ThePartitionManager->getClosestObject(to, circleRadius, FROM_BOUNDINGSPHERE_2D, filters);
    if (tallBuilding) {
        Real radius = tallBuilding->getGeometryInfo().getBoundingCircleRadius() + 2 * PATHFIND_CELL_SIZE_F;
        computeNormalRadialOffset(*from, *adjustTo, *to, tallBuilding, circleRadius + radius);
        Object* otherTallBuilding =
            ThePartitionManager->getClosestObject(adjustTo, circleRadius, FROM_BOUNDINGSPHERE_2D, filters);
        if (otherTallBuilding && otherTallBuilding != tallBuilding) {
            radius = otherTallBuilding->getGeometryInfo().getBoundingCircleRadius() + 2 * PATHFIND_CELL_SIZE_F;
            Coord3D tmpTo = *adjustTo;
            computeNormalRadialOffset(*from, *adjustTo, tmpTo, otherTallBuilding, circleRadius + radius);
        }
        return true;
    }
    return false;
}

//-----------------------------------------------------------------------------

struct LinePassableStruct {
    const Object* obj;
    LocomotorSurfaceTypeMask acceptableSurfaces;
    Int radius;
    Bool centerInCell;
    Bool blocked;
    Bool allowPinched;
};

/*static*/ Int LineOfSightQueries::linePassableCallback(Pathfinder* pathfinder,
                                                PathfindCell* from,
                                                PathfindCell* to,
                                                Int to_x,
                                                Int to_y,
                                                void* userData) {
    const LinePassableStruct* d = (const LinePassableStruct*)userData;

    Bool isCrusher = d->obj ? d->obj->getCrusherLevel() > 0 : false;
    TCheckMovementInfo info;
    info.cell.x = to_x;
    info.cell.y = to_y;
    info.layer = to->getLayer();
    info.centerInCell = d->centerInCell;
    info.radius = d->radius;
    info.considerTransient = d->blocked;
    info.acceptableSurfaces = d->acceptableSurfaces;
    if (!pathfinder->checkForMovement(d->obj, info)) {
        return 1;  // bail out
    }

    if (info.allyFixedCount || info.enemyFixed) {
        return 1;  // bail out
    }

    if (!d->allowPinched && to->getPinched()) {
        return 1;  // bail out.
    }

    // A ship's straight line does not cut along the shore (isTooNearShore): the path
    // optimizer kept the A* path off the coast only to join its corners again along the beach.
    if (!d->allowPinched && pathfinder->isTooNearShore(d->obj, d->acceptableSurfaces, d->radius, *to, to_x, to_y)) {
        return 1;  // bail out.
    }

    if (from && to->getLayer() != LAYER_GROUND && from->getLayer() == to->getLayer()) {
        if (to->getType() == PathfindCell::CELL_CLEAR) {
            return 0;
        }
    }

    if (pathfinder->validMovementPosition(isCrusher, d->acceptableSurfaces, to, from) == false) {
        return 1;  // bail out
    }

    return 0;  // keep going
}

//-----------------------------------------------------------------------------

struct GroundPathPassableStruct {
    Int diameter;
    Bool crusher;
};

/*static*/ Int LineOfSightQueries::groundPathPassableCallback(Pathfinder* pathfinder,
                                                      PathfindCell* from,
                                                      PathfindCell* to,
                                                      Int to_x,
                                                      Int to_y,
                                                      void* userData) {
    const GroundPathPassableStruct* d = (const GroundPathPassableStruct*)userData;

    Int curDiameter = pathfinder->clearCellForDiameter(d->crusher, to_x, to_y, to->getLayer(), d->diameter);
    if (curDiameter == d->diameter) {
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
Bool LineOfSightQueries::isLinePassable(const Object* obj,
                                LocomotorSurfaceTypeMask acceptableSurfaces,
                                PathfindLayerEnum layer,
                                const Coord3D& startWorld,
                                const Coord3D& endWorld,
                                Bool blocked,
                                Bool allowPinched) {
    LinePassableStruct info;
    //CRCDEBUG_LOG(("Pathfinder::isLinePassable(): %d %d %d ", m_ignoreObstacleID, m_isMapReady, m_isTunneling));

    info.obj = obj;
    info.acceptableSurfaces = acceptableSurfaces;
    this->pathfinder.getRadiusAndCenter(obj, info.radius, info.centerInCell);
    info.blocked = blocked;
    info.allowPinched = allowPinched;

    Int ret = CellLineWalker(this->pathfinder).iterateCellsAlongLine(startWorld, endWorld, layer, linePassableCallback, (void*)&info);
    return ret == 0;
}

namespace {
    struct ShoreLineStruct {
        const Object* obj;
        LocomotorSurfaceTypeMask acceptableSurfaces;
        Int radius;
    };

    Int shoreLineCallback(Pathfinder* pathfinder,
                          PathfindCell* /*from*/,
                          PathfindCell* to,
                          Int toX,
                          Int toY,
                          void* userData) {
        const ShoreLineStruct* shoreLine = static_cast<const ShoreLineStruct*>(userData);
        if (to == nullptr) {
            return 1;
        }
        return pathfinder
                       ->isTooNearShore(shoreLine->obj, shoreLine->acceptableSurfaces, shoreLine->radius, *to, toX, toY)
                   ? 1
                   : 0;
    }
}

Bool LineOfSightQueries::isLineClearOfShore(const Object* obj,
                                    LocomotorSurfaceTypeMask acceptableSurfaces,
                                    PathfindLayerEnum layer,
                                    const Coord3D& startWorld,
                                    const Coord3D& endWorld) {
    if (layer != LAYER_GROUND || (acceptableSurfaces & LOCOMOTORSURFACE_WATER) == 0 ||
        (acceptableSurfaces & (LOCOMOTORSURFACE_GROUND | LOCOMOTORSURFACE_AIR)) != 0) {
        return true;
    }
    ShoreLineStruct shoreLine;
    shoreLine.obj = obj;
    shoreLine.acceptableSurfaces = acceptableSurfaces;
    Bool centerInCell;
    this->pathfinder.getRadiusAndCenter(obj, shoreLine.radius, centerInCell);
    if (shoreLine.radius <= 0) {
        return true;
    }
    return CellLineWalker(this->pathfinder).iterateCellsAlongLine(startWorld, endWorld, layer, shoreLineCallback, &shoreLine) == 0;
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
    GroundPathPassableStruct info;

    info.diameter = pathDiameter;
    info.crusher = isCrusher;

    Int ret = CellLineWalker(this->pathfinder).iterateCellsAlongLine(startWorld, endWorld, startLayer, groundPathPassableCallback, (void*)&info);
    return ret == 0;
}
