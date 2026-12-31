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

#pragma once

class Object;
class TerrainLogic;

// Whether an infantryman can walk up to an unmanned vehicle to take it over (ActionManager::canEnterObject: "any
// infantry unit can take over any unmanned vehicle"). A vehicle afloat (a ship whose crew was shot, an amphibious
// transport on the water) is out of reach of a soldier who cannot move on water: he walked to the shore nearest it and
// ran on the spot there for good (the owner's playtest of Bay of Pigs, 30/12/2026). On land every unmanned vehicle stays
// as the game had it.
class UnmannedVehicleReach {
  public:
    explicit UnmannedVehicleReach(TerrainLogic& terrainLogic);

    // False when the vehicle stands over water and none of the infantryman's locomotors moves on water.
    bool canWalkUpTo(const Object& infantryObject, const Object& vehicleObject) const;

  private:
    TerrainLogic& terrainLogic;
};
