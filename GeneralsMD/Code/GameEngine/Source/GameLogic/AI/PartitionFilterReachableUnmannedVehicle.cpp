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

#include "GameLogic/PartitionFilterReachableUnmannedVehicle.h"

#include "Common/Team.h"
#include "GameLogic/Object.h"
#include "GameLogic/UnmannedVehicleReach.h"

PartitionFilterReachableUnmannedVehicle::PartitionFilterReachableUnmannedVehicle(
    Team& team, const UnmannedVehicleReach& unmannedVehicleReach) :
    team(team), unmannedVehicleReach(unmannedVehicleReach) {}

Bool PartitionFilterReachableUnmannedVehicle::allow(Object* otherObject) {
    if (otherObject == nullptr) {
        return false;
    }
    bool hasInfantry = false;
    for (DLINK_ITERATOR<Object> iterator = this->team.iterate_TeamMemberList(); !iterator.done(); iterator.advance()) {
        const Object* memberObject = iterator.cur();
        if (memberObject == nullptr || !memberObject->isKindOf(KINDOF_INFANTRY)) {
            continue;
        }
        hasInfantry = true;
        if (this->unmannedVehicleReach.canWalkUpTo(*memberObject, *otherObject)) {
            return true;
        }
    }
    return !hasInfantry;
}

#if defined(RTS_DEBUG)
const char* PartitionFilterReachableUnmannedVehicle::debugGetName() {
    return "PartitionFilterReachableUnmannedVehicle";
}
#endif
