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

#include "GameLogic/ObjectContentsLoader.h"

#include "Common/TestMap.h"
#include "GameLogic/ObjectContentsServices.h"

#include <format>

ObjectContentsLoader::ObjectContentsLoader(ObjectContentsServices& objectContentsServices, TestMap* testMap) :
    objectContentsServices(objectContentsServices), testMap(testMap) {}

Bool ObjectContentsLoader::load(Object& containerObject, Team& team, std::string_view objectContents) {
    const end_map::ObjectContentsList objectContentsList = this->objectContentsParser.parse(objectContents);
    if (!objectContentsList.problem.empty()) {
        this->refuse(containerObject, objectContentsList.problem);
        return FALSE;
    }
    if (objectContentsList.entries.empty()) {
        return TRUE;
    }
    if (!this->objectContentsServices.hasContain(containerObject)) {
        this->refuse(containerObject, "the object has no contain module");
        return FALSE;
    }
    std::vector<std::reference_wrapper<const ThingTemplate>> thingTemplates;
    if (!this->findTemplates(containerObject, objectContentsList, thingTemplates)) {
        return FALSE;
    }
    std::vector<std::reference_wrapper<Object>> containedObjects;
    for (std::size_t entryIndex = 0; entryIndex < objectContentsList.entries.size(); ++entryIndex) {
        const end_map::ObjectContentsEntry& entry = objectContentsList.entries.at(entryIndex);
        for (std::int64_t number = 0; number < entry.count; ++number) {
            Object* containedObject =
                this->objectContentsServices.createObject(thingTemplates.at(entryIndex), team, containerObject);
            if (containedObject == nullptr) {
                this->destroyContained(containerObject, containedObjects);
                this->refuse(containerObject, std::format("no object {} could be made", entry.templateName));
                return FALSE;
            }
            std::string reason;
            if (!this->objectContentsServices.isValidContainerFor(containerObject, *containedObject, FALSE)) {
                reason = std::format("it does not take {}", entry.templateName);
            } else if (!this->objectContentsServices.isValidContainerFor(containerObject, *containedObject, TRUE)) {
                reason = std::format("no room for {} after {} objects", entry.templateName, containedObjects.size());
            }
            if (!reason.empty()) {
                this->objectContentsServices.destroyObject(*containedObject);
                this->destroyContained(containerObject, containedObjects);
                this->refuse(containerObject, reason);
                return FALSE;
            }
            this->objectContentsServices.addToContain(containerObject, *containedObject);
            containedObjects.push_back(*containedObject);
        }
    }
    if (this->testMap != nullptr) {
        this->testMap->noteObjectContents(static_cast<UnsignedInt>(containedObjects.size()));
    }
    return TRUE;
}

Bool ObjectContentsLoader::findTemplates(const Object& containerObject,
                                         const end_map::ObjectContentsList& objectContentsList,
                                         std::vector<std::reference_wrapper<const ThingTemplate>>& thingTemplates) {
    for (const end_map::ObjectContentsEntry& entry: objectContentsList.entries) {
        const ThingTemplate* thingTemplate = this->objectContentsServices.findTemplate(entry.templateName);
        if (thingTemplate == nullptr) {
            this->refuse(containerObject, std::format("no template {}", entry.templateName));
            return FALSE;
        }
        thingTemplates.push_back(*thingTemplate);
    }
    return TRUE;
}

void ObjectContentsLoader::destroyContained(Object& containerObject,
                                            const std::vector<std::reference_wrapper<Object>>& containedObjects) {
    for (auto containedObject = containedObjects.rbegin(); containedObject != containedObjects.rend();
         ++containedObject) {
        this->objectContentsServices.removeFromContain(containerObject, containedObject->get());
        this->objectContentsServices.destroyObject(containedObject->get());
    }
}

void ObjectContentsLoader::refuse(const Object& containerObject, std::string_view reason) {
    if (this->testMap != nullptr) {
        this->testMap->noteObjectContentsRefused(containerObject, reason);
    }
}
