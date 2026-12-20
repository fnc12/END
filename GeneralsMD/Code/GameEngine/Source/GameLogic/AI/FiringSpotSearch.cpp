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

FiringSpotSearch::FiringSpotSearch(const Object& shooterObject, const LocomotorSet& locomotorSet) :
    shooterObject(shooterObject), locomotorSet(locomotorSet) {}

Bool FiringSpotSearch::exists(const Object& targetObject) const {
    return this->search(targetObject, false, nullptr);
}

Bool FiringSpotSearch::findNearest(const Object& targetObject, Coord3D& spotCoord3D) const {
    return this->search(targetObject, true, &spotCoord3D);
}

Real FiringSpotSearch::groundReach(const Object& targetObject) const {
    Real reach = 0.0f;
    for (Int slot = 0; slot < WEAPONSLOT_COUNT; ++slot) {
        const Weapon* weapon = this->shooterObject.getWeaponInWeaponSlot(static_cast<WeaponSlotType>(slot));
        if (weapon == nullptr || (weapon->getAntiMask() & WEAPON_ANTI_GROUND) == 0) {
            continue;
        }
        const Real distance =
            weapon->getAttackDistance(&this->shooterObject, &targetObject, targetObject.getPosition());
        if (distance > reach) {
            reach = distance;
        }
    }
    return reach;
}

Bool FiringSpotSearch::search(const Object& targetObject, Bool nearest, Coord3D* spotCoord3D) const {
    const Real reach = this->groundReach(targetObject);
    if (reach <= 0.0f) {
        return false;
    }
    const Coord3D& targetCoord3D = *targetObject.getPosition();
    const Coord3D& shooterCoord3D = *this->shooterObject.getPosition();
    Bool found = false;
    Real bestDistanceSquared = 0.0f;
    for (const Real part: shootingDistances) {
        for (const std::array<Real, 2>& direction: shootingDirections) {
            Coord3D pointCoord3D = targetCoord3D;
            pointCoord3D.x += direction.at(0) * reach * part;
            pointCoord3D.y += direction.at(1) * reach * part;
            if (!TheAI->pathfinder()->quickDoesPathExistWithKnownZones(this->locomotorSet,
                                                                       &shooterCoord3D,
                                                                       &pointCoord3D)) {
                continue;
            }
            if (!nearest) {
                return true;
            }
            const Real dx = pointCoord3D.x - shooterCoord3D.x;
            const Real dy = pointCoord3D.y - shooterCoord3D.y;
            const Real distanceSquared = dx * dx + dy * dy;
            if (!found || distanceSquared < bestDistanceSquared) {
                found = true;
                bestDistanceSquared = distanceSquared;
                *spotCoord3D = pointCoord3D;
            }
        }
    }
    return found;
}
