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

#include "Lib/BaseType.h"

struct Coord3D;
class LocomotorSet;
class Object;

// END @bugfix fnc12 17/12/2026 Where a unit can stand to fire at a target it cannot get to itself (a ship at a
// target on land, a soldier at a ship): points round the target within the reach of the unit's weapons against it (16
// directions, 0.9, 0.6 and 0.3 of the reach) that the unit's locomotors get it to by the pathfinder's known zones. The
// owner's Bay of Pigs playtest of 17/12/2026: a ship ordered (or hunting) to attack a target inland got no attack path
// round the island and sailed to the water nearest the target, the end of a bay or a creek out of range, and stayed
// there pressed against the shore. The points are written out, not computed with the platform's sin and cos: the logic
// must be the same on every machine.
class FiringSpotSearch {
  public:
    FiringSpotSearch(const Object& shooterObject, const LocomotorSet& locomotorSet);

    // Whether there is such a spot (the first one found).
    Bool exists(const Object& targetObject) const;

    // The spot nearest the shooter (in a straight line), if there is one.
    Bool findNearest(const Object& targetObject, Coord3D& spotCoord3D) const;

  private:
    // The reach of the shooter's weapons that hit the ground against the target (0: none).
    Real groundReach(const Object& targetObject) const;

    // Goes through the spots in their fixed order; stops at the first when nearest is false.
    Bool search(const Object& targetObject, Bool nearest, Coord3D* spotCoord3D) const;

    const Object& shooterObject;
    const LocomotorSet& locomotorSet;
};
