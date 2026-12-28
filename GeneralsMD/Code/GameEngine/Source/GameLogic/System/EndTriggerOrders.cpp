/*
**	Command & Conquer Generals Zero Hour(tm)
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

// The orders of the END triggers (see EndTriggerOrders.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/EndTriggerOrders.h"

#include "Common/ObjectStatusTypes.h"
#include "GameLogic/AI.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Object.h"
#include "GameLogic/TerrainLogic.h"
#include "GameLogic/Weapon.h"
#include "GameLogic/WeaponSet.h"

#include <utility>

void EndTriggerOrders::add(const EndTriggerOrder& endTriggerOrder) {
    this->waitingOrders.push_back(endTriggerOrder);
}

void EndTriggerOrders::giveAll() {
    while (!this->waitingOrders.empty()) {
        const std::vector<EndTriggerOrder> givenOrders = std::move(this->waitingOrders);
        this->waitingOrders.clear();
        for (const EndTriggerOrder& endTriggerOrder: givenOrders) {
            this->give(endTriggerOrder);
        }
    }
}

void EndTriggerOrders::clear() {
    this->waitingOrders.clear();
}

bool EndTriggerOrders::isEmpty() const {
    return this->waitingOrders.empty();
}

Object* EndTriggerOrders::livingObjectOf(std::int32_t objectValue) const {
    Object* object = TheGameLogic->findObjectByID(static_cast<ObjectID>(objectValue));
    if (object == nullptr || object->isEffectivelyDead() || object->testStatus(OBJECT_STATUS_DESTROYED)) {
        return nullptr;
    }
    return object;
}

Coord3D EndTriggerOrders::groundPointOf(std::int32_t positionCell) const {
    const etg::Position position = etg::Position::ofCell(positionCell);
    Coord3D groundPoint;
    groundPoint.x = static_cast<Real>(position.x);
    groundPoint.y = static_cast<Real>(position.y);
    groundPoint.z = TheTerrainLogic->getGroundHeight(groundPoint.x, groundPoint.y);
    return groundPoint;
}

void EndTriggerOrders::prepareForScriptMove(Object& orderedObject, AIUpdateInterface& aiUpdateInterface) const {
    orderedObject.releaseWeaponLock(LOCKED_TEMPORARILY);
    aiUpdateInterface.clearWaypointQueue();
    orderedObject.leaveGroup();
    aiUpdateInterface.chooseLocomotorSet(LOCOMOTORSET_NORMAL);
}

void EndTriggerOrders::give(const EndTriggerOrder& endTriggerOrder) const {
    Object* orderedObject = this->livingObjectOf(endTriggerOrder.objectValue);
    if (orderedObject == nullptr) {
        return;
    }
    // Inside a transport, a building or a tunnel the object takes no orders, as a player cannot select it there.
    if (orderedObject->isContained()) {
        return;
    }
    AIUpdateInterface* aiUpdateInterface = orderedObject->getAIUpdateInterface();
    if (aiUpdateInterface == nullptr) {
        return;
    }
    switch (endTriggerOrder.orderKind) {
        case EndTriggerOrderKind::attack: {
            Object* targetObject = this->livingObjectOf(endTriggerOrder.targetValue);
            if (targetObject == nullptr) {
                return;
            }
            // Not a forced attack: only a target the object may attack when its player clicks it (an enemy, with a
            // weapon that can hit it; WeaponSet::getAbleToAttackSpecificObject refuses an ally or a neutral only for
            // a player's command, so it is asked as one). Then the attack of the player's right click
            // (GameLogic::onDoAttackObject, AIGroup::groupAttackObject), given as EA's scripts give theirs.
            const CanAttackResult canAttackResult =
                orderedObject->getAbleToAttackSpecificObject(ATTACK_NEW_TARGET, targetObject, CMD_FROM_PLAYER);
            if (canAttackResult != ATTACKRESULT_POSSIBLE && canAttackResult != ATTACKRESULT_POSSIBLE_AFTER_MOVING) {
                return;
            }
            orderedObject->releaseWeaponLock(LOCKED_TEMPORARILY);
            orderedObject->leaveGroup();
            aiUpdateInterface->chooseLocomotorSet(LOCOMOTORSET_NORMAL);
            aiUpdateInterface->aiAttackObject(targetObject, NO_MAX_SHOTS_LIMIT, CMD_FROM_SCRIPT);
            return;
        }
        case EndTriggerOrderKind::stop:
            // As ScriptActions::doNamedStop.
            aiUpdateInterface->aiIdle(CMD_FROM_SCRIPT);
            return;
        case EndTriggerOrderKind::moveTo: {
            if (endTriggerOrder.positionCell == etg::noPositionValue) {
                return;
            }
            // As ScriptActions::doNamedMoveToWaypoint, to the point on the ground (as object.create places one).
            const Coord3D destination = this->groundPointOf(endTriggerOrder.positionCell);
            aiUpdateInterface->clearWaypointQueue();
            orderedObject->leaveGroup();
            aiUpdateInterface->chooseLocomotorSet(LOCOMOTORSET_NORMAL);
            aiUpdateInterface->aiMoveToPosition(&destination, CMD_FROM_SCRIPT);
            return;
        }
        case EndTriggerOrderKind::attackMoveTo: {
            if (endTriggerOrder.positionCell == etg::noPositionValue) {
                return;
            }
            // The player's attack-move (GameLogic::onDoAttackmoveto: the temporary weapon lock released,
            // AIGroup::groupAttackMoveToPosition), given as EA's scripts give a move, to the point on the ground.
            const Coord3D destination = this->groundPointOf(endTriggerOrder.positionCell);
            this->prepareForScriptMove(*orderedObject, *aiUpdateInterface);
            aiUpdateInterface->aiAttackMoveToPosition(&destination, NO_MAX_SHOTS_LIMIT, CMD_FROM_SCRIPT);
            return;
        }
        case EndTriggerOrderKind::attackMovePath: {
            const Waypoint* pathWaypoint = endTriggerOrder.pathWaypoint;
            if (pathWaypoint == nullptr) {
                return;
            }
            // From the named waypoint along its links, each unit on its own (as EA's TEAM_FOLLOW_WAYPOINTS with
            // asTeam false gives the attack-follow of AIAttackFollowWaypointPathState).
            this->prepareForScriptMove(*orderedObject, *aiUpdateInterface);
            aiUpdateInterface->aiAttackFollowWaypointPath(pathWaypoint, NO_MAX_SHOTS_LIMIT, CMD_FROM_SCRIPT);
            return;
        }
    }
}
