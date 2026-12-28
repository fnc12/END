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

#include "Common/TestMapSelectAndMoveOrders.h"

#include "Common/MessageStream.h"
#include "Common/TestMapListParser.h"
#include "Common/ThingTemplate.h"
#include "GameClient/CommandXlat.h"
#include "GameClient/GameClient.h"
#include "GameClient/InGameUI.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/ScriptEngine.h"
#include "GameLogic/TerrainLogic.h"

#include <cstdlib>
#include <format>
#include <iostream>
#include <string>
#include <vector>

TestMapSelectAndMoveOrders::TestMapSelectAndMoveOrders(const AsciiString& select,
                                                       const AsciiString& move,
                                                       const TestMapListParser& testMapListParser) :
    select(select), move(move), testMapListParser(testMapListParser) {}

void TestMapSelectAndMoveOrders::send(UnsignedInt frame) const {
    for (const std::vector<std::string>& order: this->testMapListParser.orders(this->select.str())) {
        if (order.size() != 2 || static_cast<UnsignedInt>(atoi(order.at(1).c_str())) != frame) {
            continue;
        }
        TheInGameUI->deselectAllDrawables();
        GameMessage* selection = TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP);
        selection->appendBooleanArgument(TRUE);
        for (const std::string& name: this->testMapListParser.names(order.at(0))) {
            Object* object = TheScriptEngine ? TheScriptEngine->getUnitNamed(AsciiString(name.c_str())) : nullptr;
            // Not a name: the first object of the template of that name (a unit a trigger made, Burton on Corridors).
            if (object == nullptr && TheGameLogic != nullptr) {
                for (Object* candidate = TheGameLogic->getFirstObject(); candidate != nullptr;
                     candidate = candidate->getNextObject()) {
                    if (candidate->getTemplate()->getName() == name.c_str()) {
                        object = candidate;
                        break;
                    }
                }
            }
            if (object == nullptr || object->getDrawable() == nullptr) {
                std::cerr << std::format("TEST_MAP error: -testMapSelect '{}': no such object\n", name.c_str());
                continue;
            }
            TheInGameUI->selectDrawable(object->getDrawable());
            selection->appendObjectIDArgument(object->getID());
        }
        std::cerr << std::format("TEST_MAP select frame={:d} count={:d}\n", frame, TheInGameUI->getSelectCount());
    }
    for (const std::vector<std::string>& order: this->testMapListParser.orders(this->move.str())) {
        if (order.size() != 3 || static_cast<UnsignedInt>(atoi(order.at(2).c_str())) != frame) {
            continue;
        }
        Coord3D position;
        position.x = static_cast<Real>(atof(order.at(0).c_str()));
        position.y = static_cast<Real>(atof(order.at(1).c_str()));
        position.z = TheTerrainLogic ? TheTerrainLogic->getGroundHeight(position.x, position.y) : 0.0f;
        // As a click on the ground does it (CommandXlat.cpp, MSG_MOUSE_LEFT_CLICK): the context command decides the
        // order, adds its messages to the stream and plays the units' voice.
        TheGameClient->evaluateContextCommand(nullptr, &position, CommandTranslator::DO_COMMAND);
        Int moveMessages = 0;
        for (GameMessage* message = TheMessageStream->getFirstMessage(); message; message = message->next()) {
            if (message->getType() == GameMessage::MSG_DO_MOVETO) {
                ++moveMessages;
            }
        }
        std::cerr << std::format("TEST_MAP move frame={:d} x={:.1f} y={:.1f} selected={:d} messages={:d}\n",
                                 frame,
                                 position.x,
                                 position.y,
                                 TheInGameUI->getSelectCount(),
                                 moveMessages);
    }
}
