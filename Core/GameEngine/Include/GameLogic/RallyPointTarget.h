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

#include "Common/GameType.h"

// A building a factory's rally point is set on, as one object sees it: the "rallying object" is the factory when the
// rally point is set (a click on the building) and each produced unit when it leaves the factory. The answers are the
// engine's own rules (ActionManager, the building's contain module): RallyPointTargetImpl. RallyPointTargetRule
// decides with them.
class RallyPointTarget {
  public:
    virtual ~RallyPointTarget() = default;

    // Whether the building is still there and alive.
    virtual bool exists() const = 0;
    virtual ObjectID getID() const = 0;
    virtual Coord3D getPosition() const = 0;
    virtual bool isStructure() const = 0;
    // Whether it is the rallying object itself (a factory's rally point on the factory).
    virtual bool isRallyingObject() const = 0;
    virtual bool isEnemyOfRallyingObject() const = 0;
    // Whether it has a contain module (something can be inside it: a garrison, a tunnel, a bunker).
    virtual bool hasContain() const = 0;
    // Whether the rallying object may enter it now, its room as it is now (ActionManager::canEnterObject).
    virtual bool canBeEnteredByRallyingObject() const = 0;
    // Whether the rallying object can attack it (ActionManager::getCanAttackObject).
    virtual bool canBeAttackedByRallyingObject() const = 0;
    // Its room, counted as the container counts it: the most it holds (ContainModuleInterface::getContainMax, 0 or
    // less: it does not count), what is inside, what the objects on their way in will take (every tunnel of a tunnel
    // network together) and what the rallying object would take.
    virtual Int getContainMax() const = 0;
    virtual Int getSlotsInUse() const = 0;
    virtual Int getSlotsWantedByObjectsWantingToEnter() const = 0;
    virtual Int getSlotsOfRallyingObject() const = 0;
};
