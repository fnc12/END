/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

Bool TestMapRallyPoint::isRequested() const {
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
    return fields.size() == 4 ? static_cast<UnsignedInt>(atoi(fields.at(3).c_str())) : 0u;
}

void TestMapRallyPoint::send() const {
    const std::vector<std::string> fields = this->fields();
    Object* object = fields.size() == 4 && TheScriptEngine
                         ? TheScriptEngine->getUnitNamed(AsciiString(fields.at(0).c_str()))
                         : nullptr;
    if (object == nullptr) {
        std::cerr << std::format("TEST_MAP error: -testMapRallyPoint '{}': no such object (name,x,y,frame)\n",
                                 this->rallyPoint.str());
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
    Object* object = fields.size() == 4 && TheScriptEngine
                         ? TheScriptEngine->getUnitNamed(AsciiString(fields.at(0).c_str()))
                         : nullptr;
    ExitInterface* exitInterface = object ? object->getObjectExitInterface() : nullptr;
    const Coord3D* rallyPoint = exitInterface ? exitInterface->getRallyPoint() : nullptr;
    if (rallyPoint == nullptr) {
        std::cerr << std::format("TEST_MAP rally_point object={} set=no\n",
                                 fields.empty() ? "-" : fields.at(0).c_str());
    } else {
        std::cerr << std::format("TEST_MAP rally_point object={} set=yes x={:.1f} y={:.1f}\n",
                                 fields.at(0).c_str(),
                                 rallyPoint->x,
                                 rallyPoint->y);
    }
}
