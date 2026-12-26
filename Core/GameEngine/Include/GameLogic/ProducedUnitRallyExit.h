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

#include <vector>

class AIUpdateInterface;
class Object;
class RallyPointTargetRule;

// A unit leaving its factory when the factory's rally point is on a building (ExitInterface::getRallyPointTargetID):
// the factory's exit module (DefaultProductionExitUpdate, QueueProductionExitUpdate) asks for its order and, for an
// enter or an attack, has it given here. Logic code: deterministic.
class ProducedUnitRallyExit {
  public:
    explicit ProducedUnitRallyExit(const RallyPointTargetRule& rallyPointTargetRule);

    // The unit's order (RallyPointTargetRule::orderFor). No target (INVALID_ID): move to rallyPoint, as before.
    ProducedUnitRallyOrder orderFor(Object& producedUnit, ObjectID rallyPointTargetID, const Coord3D& rallyPoint) const;

    // An enter or an attack order: given first, then the unit leaves the factory along exitPath in a temporary state
    // over it (AIUpdateInterface::doQuickExit, as units leave a container) and goes on with the order. False when the
    // order is a move or its building is gone (the caller gives the move along the exit path, as before).
    bool
    giveTargetOrder(AIUpdateInterface& ai, const ProducedUnitRallyOrder& order, std::vector<Coord3D>& exitPath) const;

  private:
    const RallyPointTargetRule& rallyPointTargetRule;
};
