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

#include "Common/GameType.h"

class LocomotorSet;
class Object;
class ThingTemplate;

// GeneralsX @feature fnc12 06/12/2026 Whether a rally point set on a building can be reached. The game checks a path
// for a soldier from the building (GameLogicDispatch's doSetRallyPoint): a shipyard's rally point on the water never
// passed. When the soldier has no path, each unit the building's command set builds is tried with its own normal
// locomotors from the building's exit (where new units appear), so a shipyard's rally point can be set on the water
// its ships reach. Logic code (the message runs in every player's game): deterministic.
class RallyPointPathCheck {
  public:
    explicit RallyPointPathCheck(Object& producer);

    Bool pathExists(const Coord3D& destination) const;

  private:
    Bool soldierPathExists(const Coord3D& destination) const;
    Bool producedUnitPathExists(const ThingTemplate& unit, const Coord3D& start, const Coord3D& destination) const;

    Object& producer;  // not const: its exit interface is asked for the exit position
};
