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

#pragma once

#include "GameLogic/PartitionManager.h"

class LocomotorSet;
class Object;

// END @bugfix fnc12 06/12/2026 (tentative) Only targets a ground-bound hunter can get to on its own locomotors
// (the pathfinder's terrain zones, AIUpdateInterface::isQuickPathAvailable), or that its weapons reach from where it
// stands. A hunt over water (the other shore, an island) would otherwise walk to the nearest shore and stand there.
// END @bugfix fnc12 15/12/2026 And for a ship (a hunter that moves on water only): a target on its water, or one it
// can fire at from water it can sail to. Its hunt sailed to the water nearest a target inland and waited there.
class PartitionFilterReachableTarget : public PartitionFilter {
  public:
    explicit PartitionFilterReachableTarget(const Object& hunterObject);

    Bool allow(Object* otherObject) override;

#if defined(RTS_DEBUG)
    const char* debugGetName() override;
#endif

    // Whether a hunter needs this filter: its locomotors move it on the ground (with rubble and cliffs) or on water,
    // never on both, never in the air.
    Bool appliesTo() const;

  private:
    // On the ground (with rubble and cliffs), never on water or in the air.
    Bool isGroundBound() const;

    // On water, never on the ground or in the air: a ship.
    Bool isWaterBound() const;

    // Whether a ground weapon of the hunter reaches the target from some water the hunter can sail to (points round the
    // target within its reach, the pathfinder's known zones), or the target is in the air.
    Bool canShootFromReachableWater(const Object& targetObject, const LocomotorSet& locomotorSet) const;

    const Object& hunterObject;
};
