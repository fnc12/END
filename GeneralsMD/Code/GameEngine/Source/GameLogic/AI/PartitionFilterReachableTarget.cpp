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

#include <array>

namespace {
    /// The 16 directions round a target where a ship might stand to fire at it: unit vectors written out, not computed
    /// with the platform's sin and cos (the logic must be the same on every machine).
    constexpr std::array<std::array<Real, 2>, 16> shootingDirections{{{1.0f, 0.0f},
                                                                      {0.9238795f, 0.3826834f},
                                                                      {0.7071068f, 0.7071068f},
                                                                      {0.3826834f, 0.9238795f},
                                                                      {0.0f, 1.0f},
                                                                      {-0.3826834f, 0.9238795f},
                                                                      {-0.7071068f, 0.7071068f},
                                                                      {-0.9238795f, 0.3826834f},
                                                                      {-1.0f, 0.0f},
                                                                      {-0.9238795f, -0.3826834f},
                                                                      {-0.7071068f, -0.7071068f},
                                                                      {-0.3826834f, -0.9238795f},
                                                                      {0.0f, -1.0f},
                                                                      {0.3826834f, -0.9238795f},
                                                                      {0.7071068f, -0.7071068f},
                                                                      {0.9238795f, -0.3826834f}}};

    /// How far from the target, as parts of the weapon's reach, a ship might stand to fire at it.
    constexpr std::array<Real, 3> shootingDistances{0.9f, 0.6f, 0.3f};
}

PartitionFilterReachableTarget::PartitionFilterReachableTarget(const Object& hunter) : hunter(hunter) {}

Bool PartitionFilterReachableTarget::appliesTo() const {
    return this->isGroundBound() || this->isWaterBound();
}

Bool PartitionFilterReachableTarget::isGroundBound() const {
    const AIUpdateInterface* ai = this->hunter.getAI();
    if (ai == nullptr) {
        return false;
    }
    // GeneralsX @bugfix fnc12 11/12/2026 Ground-bound is "on the ground, neither on water nor in the air": infantry walks
    // on GROUND and RUBBLE (and some units also on CLIFF), and the exact GROUND test left every foot soldier out, so the
    // computer's infantry still walked to the shore across the water from its enemy (the owner's playtest of 11/12/2026).
    const LocomotorSurfaceTypeMask surfaces = ai->getLocomotorSet().getValidSurfaces();
    return (surfaces & LOCOMOTORSURFACE_GROUND) != 0 &&
           (surfaces & (LOCOMOTORSURFACE_WATER | LOCOMOTORSURFACE_AIR)) == 0;
}

Bool PartitionFilterReachableTarget::isWaterBound() const {
    const AIUpdateInterface* ai = this->hunter.getAI();
    if (ai == nullptr) {
        return false;
    }
    const LocomotorSurfaceTypeMask surfaces = ai->getLocomotorSet().getValidSurfaces();
    return (surfaces & LOCOMOTORSURFACE_WATER) != 0 &&
           (surfaces & (LOCOMOTORSURFACE_GROUND | LOCOMOTORSURFACE_AIR)) == 0;
}

Bool PartitionFilterReachableTarget::canShootFromReachableWater(const Object& target,
                                                                const LocomotorSet& locomotorSet) const {
    // An aircraft moves: a ship's hunt may wait for it as before.
    if (target.isAirborneTarget()) {
        return true;
    }
    Real reach = 0.0f;
    for (Int slot = 0; slot < WEAPONSLOT_COUNT; ++slot) {
        const Weapon* weapon = this->hunter.getWeaponInWeaponSlot(static_cast<WeaponSlotType>(slot));
        if (weapon == nullptr || (weapon->getAntiMask() & WEAPON_ANTI_GROUND) == 0)
            continue;
        const Real distance = weapon->getAttackDistance(&this->hunter, &target, target.getPosition());
        if (distance > reach)
            reach = distance;
    }
    if (reach <= 0.0f) {
        return false;
    }
    const Coord3D& targetPosition = *target.getPosition();
    for (const Real part: shootingDistances) {
        for (const std::array<Real, 2>& direction: shootingDirections) {
            Coord3D point = targetPosition;
            point.x += direction.at(0) * reach * part;
            point.y += direction.at(1) * reach * part;
            if (TheAI->pathfinder()->quickDoesPathExistWithKnownZones(locomotorSet,
                                                                      this->hunter.getPosition(),
                                                                      &point)) {
                return true;
            }
        }
    }
    return false;
}

Bool PartitionFilterReachableTarget::allow(Object* other) {
    if (other == nullptr) {
        return false;
    }
    const Object& target = *other;
    for (Int slot = 0; slot < WEAPONSLOT_COUNT; ++slot) {
        const Weapon* weapon = this->hunter.getWeaponInWeaponSlot(static_cast<WeaponSlotType>(slot));
        if (weapon != nullptr && weapon->isWithinAttackRange(&this->hunter, &target)) {
            return true;
        }
    }
    const AIUpdateInterface* ai = this->hunter.getAI();
    if (ai == nullptr) {
        return true;
    }
    // GeneralsX @bugfix fnc12 13/12/2026 Only a path the zones already show: a structure placed a moment ago has none
    // yet, and the UI's quick check said yes (the owner's online game of 13/12/2026).
    if (TheAI->pathfinder()->quickDoesPathExistWithKnownZones(ai->getLocomotorSet(),
                                                              this->hunter.getPosition(),
                                                              target.getPosition()))
        return true;
    // GeneralsX @bugfix fnc12 15/12/2026 A ship hunts a target on land only if it can fire at it from water it can sail
    // to: its hunt took any enemy, sailed to the water nearest it, deep into the narrow bays between the lobes of Bay
    // of Pigs, and waited there out of range (the owner's playtest of 15/12/2026).
    return this->isWaterBound() && this->canShootFromReachableWater(target, ai->getLocomotorSet());
}

#if defined(RTS_DEBUG)
const char* PartitionFilterReachableTarget::debugGetName() {
    return "PartitionFilterReachableTarget";
}
#endif
