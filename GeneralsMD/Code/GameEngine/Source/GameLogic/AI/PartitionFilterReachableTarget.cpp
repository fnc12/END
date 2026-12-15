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
#include "GameLogic/LocomotorSet.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Object.h"
#include "GameLogic/Weapon.h"

PartitionFilterReachableTarget::PartitionFilterReachableTarget(const Object& hunter) : hunter(hunter) {}

Bool PartitionFilterReachableTarget::appliesTo() const {
    const AIUpdateInterface* ai = this->hunter.getAI();
    if (ai == nullptr)
        return false;
    // GeneralsX @bugfix fnc12 11/12/2026 Ground-bound is "on the ground, neither on water nor in the air": infantry walks
    // on GROUND and RUBBLE (and some units also on CLIFF), and the exact GROUND test left every foot soldier out, so the
    // computer's infantry still walked to the shore across the water from its enemy (the owner's playtest of 11/12/2026).
    const LocomotorSurfaceTypeMask surfaces = ai->getLocomotorSet().getValidSurfaces();
    return (surfaces & LOCOMOTORSURFACE_GROUND) != 0 &&
           (surfaces & (LOCOMOTORSURFACE_WATER | LOCOMOTORSURFACE_AIR)) == 0;
}

Bool PartitionFilterReachableTarget::allow(Object* other) {
    if (other == nullptr)
        return false;
    const Object& target = *other;
    for (Int slot = 0; slot < WEAPONSLOT_COUNT; ++slot) {
        const Weapon* weapon = this->hunter.getWeaponInWeaponSlot(static_cast<WeaponSlotType>(slot));
        if (weapon != nullptr && weapon->isWithinAttackRange(&this->hunter, &target))
            return true;
    }
    const AIUpdateInterface* ai = this->hunter.getAI();
    // GeneralsX @bugfix fnc12 13/12/2026 Only a path the zones already show: a structure placed a moment ago has none
    // yet, and the UI's quick check said yes (the owner's online game of 13/12/2026).
    return ai == nullptr || TheAI->pathfinder()->quickDoesPathExistWithKnownZones(ai->getLocomotorSet(),
                                                                                  this->hunter.getPosition(),
                                                                                  target.getPosition());
}

#if defined(RTS_DEBUG)
const char* PartitionFilterReachableTarget::debugGetName() {
    return "PartitionFilterReachableTarget";
}
#endif
