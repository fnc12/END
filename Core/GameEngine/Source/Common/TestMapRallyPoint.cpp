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

#include "Common/TestMapRallyPoint.h"

#include "Common/MessageStream.h"
#include "GameLogic/Module/UpdateModule.h"
#include "GameLogic/Object.h"
#include "GameLogic/ScriptEngine.h"
#include "GameLogic/TerrainLogic.h"

#include <cstdlib>
#include <format>
#include <iostream>
#include <string_view>

TestMapRallyPoint::TestMapRallyPoint(const AsciiString& rallyPoint) : rallyPoint(rallyPoint) {}

bool TestMapRallyPoint::isRequested() const {
    return this->rallyPoint.isNotEmpty();
}

std::vector<std::string> TestMapRallyPoint::fields() const {
    std::vector<std::string> fields;
    std::string field;
    for (const char character: std::string_view(this->rallyPoint.str())) {
        if (character == ',') {
            fields.push_back(field);
            field.clear();
        } else {
            field.push_back(character);
        }
    }
    fields.push_back(field);
    return fields;
}

UnsignedInt TestMapRallyPoint::frame() const {
    const std::vector<std::string> fields = this->fields();
    if (fields.size() == 4 || fields.size() == 3) {
        return static_cast<UnsignedInt>(atoi(fields.back().c_str()));
    }
    return 0u;
}

Object* TestMapRallyPoint::objectNamed(const std::string& name) const {
    return TheScriptEngine ? TheScriptEngine->getUnitNamed(AsciiString(name.c_str())) : nullptr;
}

void TestMapRallyPoint::send() const {
    const std::vector<std::string> fields = this->fields();
    Object* object = fields.size() == 4 || fields.size() == 3 ? this->objectNamed(fields.at(0)) : nullptr;
    if (object == nullptr) {
        std::cerr << std::format(
            "TEST_MAP error: -testMapRallyPoint '{}': no such object (name,x,y,frame or name,target,frame)\n",
            this->rallyPoint.str());
        return;
    }
    if (fields.size() == 3) {
        Object* target = this->objectNamed(fields.at(1));
        if (target == nullptr) {
            std::cerr << std::format("TEST_MAP error: -testMapRallyPoint '{}': no such target\n",
                                     this->rallyPoint.str());
            return;
        }
        GameMessage* message = TheMessageStream->appendMessage(GameMessage::MSG_SET_RALLY_POINT);
        message->appendObjectIDArgument(object->getID());
        message->appendLocationArgument(*target->getPosition());
        message->appendObjectIDArgument(target->getID());
        return;
    }
    Coord3D destination;
    destination.x = static_cast<Real>(atof(fields.at(1).c_str()));
    destination.y = static_cast<Real>(atof(fields.at(2).c_str()));
    destination.z = TheTerrainLogic ? TheTerrainLogic->getGroundHeight(destination.x, destination.y) : 0.0f;
    GameMessage* message = TheMessageStream->appendMessage(GameMessage::MSG_SET_RALLY_POINT);
    message->appendObjectIDArgument(object->getID());
    message->appendLocationArgument(destination);
}

void TestMapRallyPoint::print() const {
    const std::vector<std::string> fields = this->fields();
    Object* object = fields.size() == 4 || fields.size() == 3 ? this->objectNamed(fields.at(0)) : nullptr;
    ExitInterface* exitInterface = object ? object->getObjectExitInterface() : nullptr;
    const Coord3D* rallyPoint = exitInterface ? exitInterface->getRallyPoint() : nullptr;
    if (rallyPoint == nullptr) {
        std::cerr << std::format("TEST_MAP rally_point object={} set=no\n", fields.at(0));
        return;
    }
    std::string onTarget;
    if (fields.size() == 3) {
        const Object* target = this->objectNamed(fields.at(1));
        const bool isOnTarget = target != nullptr && exitInterface->getRallyPointTargetID() == target->getID();
        onTarget = std::format(" target={} on_target={}", fields.at(1), isOnTarget ? "yes" : "no");
    }
    std::cerr << std::format("TEST_MAP rally_point object={} set=yes x={:.1f} y={:.1f}{}\n",
                             fields.at(0),
                             rallyPoint->x,
                             rallyPoint->y,
                             onTarget);
}
