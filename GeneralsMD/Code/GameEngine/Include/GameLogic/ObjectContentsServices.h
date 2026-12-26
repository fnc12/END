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

#include "Lib/BaseType.h"

#include <string_view>

class Object;
class Team;
class ThingTemplate;

// What ObjectContentsLoader needs of the engine to put a map object's objectContents inside it: the thing templates
// (ThingFactory), new objects, and the container's contain module (ContainModuleInterface).
class ObjectContentsServices {
  public:
    virtual ~ObjectContentsServices() = default;

    // The thing template of this name, null when the game has none.
    virtual const ThingTemplate* findTemplate(std::string_view templateName) const = 0;

    // Whether the object has a contain module (Object::getContain).
    virtual Bool hasContain(const Object& containerObject) const = 0;

    // A new object of the template on the team, at the container's position; null when none was made.
    virtual Object* createObject(const ThingTemplate& thingTemplate, Team& team, const Object& containerObject) = 0;

    // The container's ContainModuleInterface::isValidContainerFor: whether it takes the object, and with
    // checkCapacity whether it has room for it now (ContainMax; a Tunnel Network: its player's whole network).
    virtual Bool
    isValidContainerFor(const Object& containerObject, const Object& containedObject, Bool checkCapacity) const = 0;

    // ContainModuleInterface::addToContain, without the enter sound.
    virtual void addToContain(Object& containerObject, Object& containedObject) = 0;

    // ContainModuleInterface::removeFromContain.
    virtual void removeFromContain(Object& containerObject, Object& containedObject) = 0;

    // GameLogic::destroyObject.
    virtual void destroyObject(Object& object) = 0;
};
