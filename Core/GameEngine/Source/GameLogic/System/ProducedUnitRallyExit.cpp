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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/ProducedUnitRallyExit.h"

#include "GameLogic/GameLogic.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Object.h"
#include "GameLogic/RallyPointTargetImpl.h"
#include "GameLogic/RallyPointTargetRule.h"
#include "GameLogic/Weapon.h"

ProducedUnitRallyExit::ProducedUnitRallyExit(const RallyPointTargetRule& rallyPointTargetRule) :
    rallyPointTargetRule(rallyPointTargetRule) {}

ProducedUnitRallyOrder
ProducedUnitRallyExit::orderFor(Object& producedUnit, ObjectID rallyPointTargetID, const Coord3D& rallyPoint) const {
    if (rallyPointTargetID == INVALID_ID) {
        ProducedUnitRallyOrder order;
        order.position = rallyPoint;
        return order;
    }
    const RallyPointTargetImpl rallyPointTarget(TheGameLogic->findObjectByID(rallyPointTargetID), producedUnit);
    return this->rallyPointTargetRule.orderFor(rallyPointTarget, rallyPoint);
}

bool ProducedUnitRallyExit::giveTargetOrder(AIUpdateInterface& ai, const ProducedUnitRallyOrder& order) const {
    Object* targetObject = TheGameLogic->findObjectByID(order.targetID);
    if (targetObject == nullptr) {
        return false;
    }
    // The player's order: the rally point is where the player clicked. From the AI (CMD_FROM_AI) a human player's
    // unit does not go after its target (AIAttackApproachTargetState: not allowed to chase), it attacks only in range.
    switch (order.type) {
        case ProducedUnitRallyOrderType::enterContainer:
            ai.aiEnter(targetObject, CMD_FROM_PLAYER);
            break;
        case ProducedUnitRallyOrderType::attackObject:
            ai.aiAttackObject(targetObject, NO_MAX_SHOTS_LIMIT, CMD_FROM_PLAYER);
            break;
        case ProducedUnitRallyOrderType::moveToPosition:
            return false;
    }
    return true;
}
