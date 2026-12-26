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

#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "ObjectContentsServicesMock.h"

const ThingTemplate* ObjectContentsServicesMock::findTemplate(std::string_view templateName) const {
    this->calls.push_back(FindTemplateCall{std::string(templateName)});
    if (const auto found = this->templates.find(std::string(templateName)); found != this->templates.end()) {
        return found->second;
    }
    return nullptr;
}

Bool ObjectContentsServicesMock::hasContain(const Object& containerObject) const {
    this->calls.push_back(HasContainCall{&containerObject});
    return this->hasContainResult;
}

Object* ObjectContentsServicesMock::createObject(const ThingTemplate& thingTemplate,
                                                 Team& team,
                                                 const Object& containerObject) {
    this->calls.push_back(CreateObjectCall{&thingTemplate, &team, &containerObject});
    if (this->createdCount >= this->createdObjects.size()) {
        return nullptr;
    }
    return this->createdObjects.at(this->createdCount++);
}

Bool ObjectContentsServicesMock::isValidContainerFor(const Object& containerObject,
                                                     const Object& containedObject,
                                                     Bool checkCapacity) const {
    this->calls.push_back(IsValidContainerForCall{&containerObject, &containedObject, checkCapacity});
    if (!checkCapacity) {
        return this->takesObjects;
    }
    return this->containedCount < this->room;
}

void ObjectContentsServicesMock::addToContain(Object& containerObject, Object& containedObject) {
    this->calls.push_back(AddToContainCall{&containerObject, &containedObject});
    ++this->containedCount;
}

void ObjectContentsServicesMock::removeFromContain(Object& containerObject, Object& containedObject) {
    this->calls.push_back(RemoveFromContainCall{&containerObject, &containedObject});
    --this->containedCount;
}

void ObjectContentsServicesMock::destroyObject(Object& object) {
    this->calls.push_back(DestroyObjectCall{&object});
}
