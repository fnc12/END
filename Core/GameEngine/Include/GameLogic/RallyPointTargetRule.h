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

#include "GameLogic/ProducedUnitRallyOrder.h"

class RallyPointTarget;

// A factory's rally point on a building (owner, 26.12, as in Warcraft 3): units leaving the factory go into the
// building (a bunker, a tunnel network, a civilian building) or attack it (an enemy's). Logic code (the decisions run
// in every player's game): deterministic, no state.
class RallyPointTargetRule {
  public:
    // Whether a click on the target sets the factory's rally point on it (the factory is the rallying object): a live
    // building other than the factory, an enemy's or one with a contain module. Otherwise the click sets the rally
    // point on the ground, as before.
    bool canBeRallyPointTarget(const RallyPointTarget& rallyPointTarget) const;

    // What a unit leaving the factory does (the unit is the rallying object); rallyPoint is where the building was when
    // the rally point was set. Gone: move to rallyPoint. An enemy's: attack it, or move to it when the unit cannot
    // attack it. Otherwise enter it when the unit may and it still has room after the objects already on their way in;
    // move next to it when not.
    ProducedUnitRallyOrder orderFor(const RallyPointTarget& rallyPointTarget, const Coord3D& rallyPoint) const;

  private:
    bool hasRoomForRallyingObject(const RallyPointTarget& rallyPointTarget) const;
};
