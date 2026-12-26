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

#include <cstddef>
#include <map>
#include <string>
#include <variant>
#include <vector>

// ObjectContentsServices for the tests: records every call in `calls` (the arguments copied, objects by address) and
// answers with its public fields. Nothing of the engine is touched; the objects are addresses it is given.
class ObjectContentsServicesMock final : public ObjectContentsServices {
  public:
    struct FindTemplateCall {
        std::string templateName;

        bool operator==(const FindTemplateCall&) const = default;
    };

    struct HasContainCall {
        const Object* containerObject = nullptr;

        bool operator==(const HasContainCall&) const = default;
    };

    struct CreateObjectCall {
        const ThingTemplate* thingTemplate = nullptr;
        const Team* team = nullptr;
        const Object* containerObject = nullptr;

        bool operator==(const CreateObjectCall&) const = default;
    };

    struct IsValidContainerForCall {
        const Object* containerObject = nullptr;
        const Object* containedObject = nullptr;
        Bool checkCapacity = FALSE;

        bool operator==(const IsValidContainerForCall&) const = default;
    };

    struct AddToContainCall {
        const Object* containerObject = nullptr;
        const Object* containedObject = nullptr;

        bool operator==(const AddToContainCall&) const = default;
    };

    struct RemoveFromContainCall {
        const Object* containerObject = nullptr;
        const Object* containedObject = nullptr;

        bool operator==(const RemoveFromContainCall&) const = default;
    };

    struct DestroyObjectCall {
        const Object* object = nullptr;

        bool operator==(const DestroyObjectCall&) const = default;
    };

    using Call = std::variant<FindTemplateCall,
                              HasContainCall,
                              CreateObjectCall,
                              IsValidContainerForCall,
                              AddToContainCall,
                              RemoveFromContainCall,
                              DestroyObjectCall>;

    // The calls in the order they were made; the const methods (as the interface's) record too.
    mutable std::vector<Call> calls;

    // What the methods answer: findTemplate the template of the name (null for a name not here); createObject the
    // next of createdObjects (null once they are used up); isValidContainerFor without capacity takesObjects, with
    // capacity whether fewer than room objects are inside (added and not removed).
    std::map<std::string, const ThingTemplate*> templates;
    Bool hasContainResult = TRUE;
    std::vector<Object*> createdObjects;
    Bool takesObjects = TRUE;
    std::size_t room = 0;

    const ThingTemplate* findTemplate(std::string_view templateName) const override;
    Bool hasContain(const Object& containerObject) const override;
    Object* createObject(const ThingTemplate& thingTemplate, Team& team, const Object& containerObject) override;
    Bool isValidContainerFor(const Object& containerObject,
                             const Object& containedObject,
                             Bool checkCapacity) const override;
    void addToContain(Object& containerObject, Object& containedObject) override;
    void removeFromContain(Object& containerObject, Object& containedObject) override;
    void destroyObject(Object& object) override;

  private:
    std::size_t createdCount = 0;
    std::size_t containedCount = 0;
};
