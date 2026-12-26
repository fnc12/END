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

#include "GameLogic/RallyPointTargetRule.h"

#include "GameLogic/RallyPointTarget.h"

bool RallyPointTargetRule::canBeRallyPointTarget(const RallyPointTarget& rallyPointTarget) const {
    return rallyPointTarget.exists() && rallyPointTarget.isStructure() && !rallyPointTarget.isRallyingObject() &&
           (rallyPointTarget.isEnemyOfRallyingObject() || rallyPointTarget.hasContain());
}

ProducedUnitRallyOrder RallyPointTargetRule::orderFor(const RallyPointTarget& rallyPointTarget,
                                                      const Coord3D& rallyPoint) const {
    ProducedUnitRallyOrder order;
    if (!rallyPointTarget.exists()) {
        order.position = rallyPoint;
        return order;
    }
    order.position = rallyPointTarget.getPosition();
    if (rallyPointTarget.isEnemyOfRallyingObject()) {
        if (rallyPointTarget.canBeAttackedByRallyingObject()) {
            order.type = ProducedUnitRallyOrderType::attackObject;
            order.targetID = rallyPointTarget.getID();
        }
        return order;
    }
    if (rallyPointTarget.canBeEnteredByRallyingObject() && this->hasRoomForRallyingObject(rallyPointTarget)) {
        order.type = ProducedUnitRallyOrderType::enterContainer;
        order.targetID = rallyPointTarget.getID();
    }
    return order;
}

// canBeEnteredByRallyingObject looked at the room as it is now; the units already walking in (an earlier unit of the
// same factory still on its way) take theirs first, so a unit that would find the building full when it arrives stays
// next to it instead of stopping on the way (AIEnterState gives up wherever the building fills).
bool RallyPointTargetRule::hasRoomForRallyingObject(const RallyPointTarget& rallyPointTarget) const {
    const Int containMax = rallyPointTarget.getContainMax();
    if (containMax <= 0) {
        // A container that does not count its room (EA's -1, "I don't care"): it took the unit above.
        return true;
    }
    // Read one by one: the operands of + are evaluated in no fixed order (MSVC goes right to left).
    const Int slotsInUse = rallyPointTarget.getSlotsInUse();
    const Int slotsWanted = rallyPointTarget.getSlotsWantedByObjectsWantingToEnter();
    const Int slotsOfRallyingObject = rallyPointTarget.getSlotsOfRallyingObject();
    return slotsInUse + slotsWanted + slotsOfRallyingObject <= containMax;
}
