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

#include "GameLogic/RallyPointTarget.h"

class Object;

// RallyPointTarget of the game: the building (null when it is gone) as the rallying object sees it, through the
// engine's own rules (ActionManager, the building's contain module).
class RallyPointTargetImpl final : public RallyPointTarget {
  public:
    RallyPointTargetImpl(Object* targetObject, Object& rallyingObject);

    bool exists() const override;
    ObjectID getID() const override;
    Coord3D getPosition() const override;
    bool isStructure() const override;
    bool isRallyingObject() const override;
    bool isEnemyOfRallyingObject() const override;
    bool hasContain() const override;
    bool canBeEnteredByRallyingObject() const override;
    bool canBeAttackedByRallyingObject() const override;
    Int getContainMax() const override;
    Int getSlotsInUse() const override;
    Int getSlotsWantedByObjectsWantingToEnter() const override;
    Int getSlotsOfRallyingObject() const override;

  private:
    Object* targetObject = nullptr;
    Object& rallyingObject;
};
