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

#include "GameLogic/UnmannedVehicleReach.h"

#include "GameLogic/LocomotorSet.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Object.h"
#include "GameLogic/TerrainLogic.h"

UnmannedVehicleReach::UnmannedVehicleReach(TerrainLogic& terrainLogic) : terrainLogic(terrainLogic) {}

bool UnmannedVehicleReach::canWalkUpTo(const Object& infantryObject, const Object& vehicleObject) const {
    const Coord3D& vehiclePosition = *vehicleObject.getPosition();
    if (!this->terrainLogic.isUnderwater(vehiclePosition.x, vehiclePosition.y)) {
        return true;
    }
    const AIUpdateInterface* aiUpdateInterface = infantryObject.getAI();
    if (aiUpdateInterface == nullptr) {
        return false;
    }
    return (aiUpdateInterface->getLocomotorSet().getValidSurfaces() & LOCOMOTORSURFACE_WATER) != 0;
}
