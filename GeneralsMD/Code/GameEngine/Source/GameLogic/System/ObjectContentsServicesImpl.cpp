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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/ObjectContentsServicesImpl.h"

#include "Common/ThingFactory.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Module/ContainModule.h"
#include "GameLogic/Object.h"

const ThingTemplate* ObjectContentsServicesImpl::findTemplate(std::string_view templateName) const {
    // ThingFactory finds templates by AsciiString (its hash map's key).
    return TheThingFactory->findTemplate(AsciiString(templateName.data(), static_cast<int>(templateName.size())));
}

Bool ObjectContentsServicesImpl::hasContain(const Object& containerObject) const {
    return containerObject.getContain() != nullptr;
}

Object* ObjectContentsServicesImpl::createObject(const ThingTemplate& thingTemplate,
                                                 Team& team,
                                                 const Object& containerObject) {
    Object* object = TheThingFactory->newObject(&thingTemplate, &team);
    if (object != nullptr) {
        object->setPosition(containerObject.getPosition());
    }
    return object;
}

Bool ObjectContentsServicesImpl::isValidContainerFor(const Object& containerObject,
                                                     const Object& containedObject,
                                                     Bool checkCapacity) const {
    if (ContainModuleInterface* contain = containerObject.getContain()) {
        return contain->isValidContainerFor(&containedObject, checkCapacity);
    }
    return FALSE;
}

void ObjectContentsServicesImpl::addToContain(Object& containerObject, Object& containedObject) {
    if (ContainModuleInterface* contain = containerObject.getContain()) {
        contain->enableLoadSounds(FALSE);
        contain->addToContain(&containedObject);
        contain->enableLoadSounds(TRUE);
    }
}

void ObjectContentsServicesImpl::removeFromContain(Object& containerObject, Object& containedObject) {
    if (ContainModuleInterface* contain = containerObject.getContain()) {
        contain->removeFromContain(&containedObject);
    }
}

void ObjectContentsServicesImpl::destroyObject(Object& object) {
    TheGameLogic->destroyObject(&object);
}
