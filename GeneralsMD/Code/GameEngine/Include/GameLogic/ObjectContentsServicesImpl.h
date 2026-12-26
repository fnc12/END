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

#include "GameLogic/ObjectContentsServices.h"

// ObjectContentsServices of the game: TheThingFactory, the container's contain module, TheGameLogic.
class ObjectContentsServicesImpl final : public ObjectContentsServices {
  public:
    const ThingTemplate* findTemplate(std::string_view templateName) const override;

    Bool hasContain(const Object& containerObject) const override;

    Object* createObject(const ThingTemplate& thingTemplate, Team& team, const Object& containerObject) override;

    Bool isValidContainerFor(const Object& containerObject,
                             const Object& containedObject,
                             Bool checkCapacity) const override;

    void addToContain(Object& containerObject, Object& containedObject) override;

    void removeFromContain(Object& containerObject, Object& containedObject) override;

    void destroyObject(Object& object) override;
};
