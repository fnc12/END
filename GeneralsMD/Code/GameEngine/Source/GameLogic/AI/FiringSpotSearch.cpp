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

#include "GameLogic/FiringSpotSearch.h"

#include "GameLogic/AI.h"
#include "GameLogic/AIPathfind.h"
#include "GameLogic/LocomotorSet.h"
#include "GameLogic/Object.h"
#include "GameLogic/Weapon.h"

#include <array>

namespace {
    /// The 16 directions round a target where a unit might stand to fire at it: unit vectors written out.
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

    /// How far from the target, as parts of the weapon's reach, a unit might stand to fire at it.
    constexpr std::array<Real, 3> shootingDistances{0.9f, 0.6f, 0.3f};
}

FiringSpotSearch::FiringSpotSearch(const Object& shooter, const LocomotorSet& locomotorSet) :
    shooter(shooter), locomotorSet(locomotorSet) {}

Bool FiringSpotSearch::exists(const Object& target) const {
    return this->search(target, false, nullptr);
}

Bool FiringSpotSearch::findNearest(const Object& target, Coord3D& spot) const {
    return this->search(target, true, &spot);
}

Real FiringSpotSearch::groundReach(const Object& target) const {
    Real reach = 0.0f;
    for (Int slot = 0; slot < WEAPONSLOT_COUNT; ++slot) {
        const Weapon* weapon = this->shooter.getWeaponInWeaponSlot(static_cast<WeaponSlotType>(slot));
        if (weapon == nullptr || (weapon->getAntiMask() & WEAPON_ANTI_GROUND) == 0) {
            continue;
        }
        const Real distance = weapon->getAttackDistance(&this->shooter, &target, target.getPosition());
        if (distance > reach) {
            reach = distance;
        }
    }
    return reach;
}

Bool FiringSpotSearch::search(const Object& target, Bool nearest, Coord3D* spot) const {
    const Real reach = this->groundReach(target);
    if (reach <= 0.0f) {
        return false;
    }
    const Coord3D& targetPosition = *target.getPosition();
    const Coord3D& shooterPosition = *this->shooter.getPosition();
    Bool found = false;
    Real bestDistanceSquared = 0.0f;
    for (const Real part: shootingDistances) {
        for (const std::array<Real, 2>& direction: shootingDirections) {
            Coord3D point = targetPosition;
            point.x += direction.at(0) * reach * part;
            point.y += direction.at(1) * reach * part;
            if (!TheAI->pathfinder()->quickDoesPathExistWithKnownZones(this->locomotorSet, &shooterPosition, &point)) {
                continue;
            }
            if (!nearest) {
                return true;
            }
            const Real dx = point.x - shooterPosition.x;
            const Real dy = point.y - shooterPosition.y;
            const Real distanceSquared = dx * dx + dy * dy;
            if (!found || distanceSquared < bestDistanceSquared) {
                found = true;
                bestDistanceSquared = distanceSquared;
                *spot = point;
            }
        }
    }
    return found;
}
