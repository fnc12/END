/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

#include "GameLogic/PartitionFilterReachableTarget.h"

#include "GameLogic/AI.h"
#include "GameLogic/AIPathfind.h"
#include "GameLogic/FiringSpotSearch.h"
#include "GameLogic/LocomotorSet.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Object.h"
#include "GameLogic/Weapon.h"

PartitionFilterReachableTarget::PartitionFilterReachableTarget(const Object& hunterObject) :
    hunterObject(hunterObject) {}

Bool PartitionFilterReachableTarget::appliesTo() const {
    return this->isGroundBound() || this->isWaterBound();
}

Bool PartitionFilterReachableTarget::isGroundBound() const {
    const AIUpdateInterface* aiUpdateInterface = this->hunterObject.getAI();
    if (aiUpdateInterface == nullptr) {
        return false;
    }
    // END @bugfix fnc12 11/12/2026 Ground-bound is "on the ground, neither on water nor in the air": infantry walks
    // on GROUND and RUBBLE (and some units also on CLIFF), and the exact GROUND test left every foot soldier out, so the
    // computer's infantry still walked to the shore across the water from its enemy (the owner's playtest of 11/12/2026).
    const LocomotorSurfaceTypeMask surfaces = aiUpdateInterface->getLocomotorSet().getValidSurfaces();
    return (surfaces & LOCOMOTORSURFACE_GROUND) != 0 &&
           (surfaces & (LOCOMOTORSURFACE_WATER | LOCOMOTORSURFACE_AIR)) == 0;
}

Bool PartitionFilterReachableTarget::isWaterBound() const {
    const AIUpdateInterface* aiUpdateInterface = this->hunterObject.getAI();
    if (aiUpdateInterface == nullptr) {
        return false;
    }
    const LocomotorSurfaceTypeMask surfaces = aiUpdateInterface->getLocomotorSet().getValidSurfaces();
    return (surfaces & LOCOMOTORSURFACE_WATER) != 0 &&
           (surfaces & (LOCOMOTORSURFACE_GROUND | LOCOMOTORSURFACE_AIR)) == 0;
}

Bool PartitionFilterReachableTarget::canShootFromReachableWater(const Object& targetObject,
                                                                const LocomotorSet& locomotorSet) const {
    // An aircraft moves: a ship's hunt may wait for it as before.
    if (targetObject.isAirborneTarget()) {
        return true;
    }
    // END @refactor fnc12 17/12/2026 The spots round the target are FiringSpotSearch's, the ones the ship's
    // approach then sails to (AIUpdateInterface::doPathfind).
    return FiringSpotSearch(this->hunterObject, locomotorSet).exists(targetObject);
}

Bool PartitionFilterReachableTarget::allow(Object* otherObject) {
    if (otherObject == nullptr) {
        return false;
    }
    const Object& targetObject = *otherObject;
    for (Int slot = 0; slot < WEAPONSLOT_COUNT; ++slot) {
        const Weapon* weapon = this->hunterObject.getWeaponInWeaponSlot(static_cast<WeaponSlotType>(slot));
        if (weapon != nullptr && weapon->isWithinAttackRange(&this->hunterObject, &targetObject)) {
            return true;
        }
    }
    const AIUpdateInterface* aiUpdateInterface = this->hunterObject.getAI();
    if (aiUpdateInterface == nullptr) {
        return true;
    }
    // END @bugfix fnc12 13/12/2026 Only a path the zones already show: a structure placed a moment ago has none
    // yet, and the UI's quick check said yes (the owner's online game of 13/12/2026).
    if (TheAI->pathfinder()->quickDoesPathExistWithKnownZones(aiUpdateInterface->getLocomotorSet(),
                                                              this->hunterObject.getPosition(),
                                                              targetObject.getPosition())) {
        return true;
    }
    // END @bugfix fnc12 15/12/2026 A ship hunts a target on land only if it can fire at it from water it can sail
    // to: its hunt took any enemy, sailed to the water nearest it, deep into the narrow bays between the lobes of Bay
    // of Pigs, and waited there out of range (the owner's playtest of 15/12/2026).
    return this->isWaterBound() && this->canShootFromReachableWater(targetObject, aiUpdateInterface->getLocomotorSet());
}

#if defined(RTS_DEBUG)
const char* PartitionFilterReachableTarget::debugGetName() {
    return "PartitionFilterReachableTarget";
}
#endif
