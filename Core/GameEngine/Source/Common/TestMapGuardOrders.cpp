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

#include "Common/TestMapGuardOrders.h"

#include "Common/MessageStream.h"
#include "Common/TestMapListParser.h"
#include "GameClient/InGameUI.h"
#include "GameLogic/Object.h"
#include "GameLogic/ScriptEngine.h"
#include "GameLogic/TerrainLogic.h"

#include <cstdlib>
#include <format>
#include <iostream>
#include <string>
#include <vector>

TestMapGuardOrders::TestMapGuardOrders(const AsciiString& guard, const TestMapListParser& testMapListParser) :
    guard(guard), testMapListParser(testMapListParser) {}

std::optional<GuardMode> TestMapGuardOrders::guardModeNamed(std::string_view name) const {
    if (name == "normal") {
        return GUARDMODE_NORMAL;
    }
    if (name == "without_pursuit") {
        return GUARDMODE_GUARD_WITHOUT_PURSUIT;
    }
    if (name == "flying_only") {
        return GUARDMODE_GUARD_FLYING_UNITS_ONLY;
    }
    return std::nullopt;
}

void TestMapGuardOrders::selectForOrder(const Object& object) const {
    if (TheInGameUI != nullptr && object.getDrawable() != nullptr) {
        TheInGameUI->deselectAllDrawables();
        TheInGameUI->selectDrawable(object.getDrawable());
    }
    GameMessage* selection = TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
    selection->appendBooleanArgument(true);
    selection->appendObjectIDArgument(object.getID());
}

void TestMapGuardOrders::send(UnsignedInt frame) const {
    for (const std::vector<std::string>& order: this->testMapListParser.orders(this->guard.str())) {
        if ((order.size() != 4 && order.size() != 5) || static_cast<UnsignedInt>(atoi(order.at(3).c_str())) != frame) {
            continue;
        }
        Object* object = TheScriptEngine ? TheScriptEngine->getUnitNamed(AsciiString(order.at(0).c_str())) : nullptr;
        if (object == nullptr) {
            std::cerr << std::format("TEST_MAP error: -testMapGuard '{}': no such object\n", order.at(0).c_str());
            continue;
        }
        const std::string modeName = order.size() == 5 ? order.at(4) : std::string("normal");
        const std::optional<GuardMode> guardMode = this->guardModeNamed(modeName);
        if (!guardMode.has_value()) {
            std::cerr << std::format("TEST_MAP error: -testMapGuard '{}': no such guard mode '{}'\n",
                                     order.at(0).c_str(),
                                     modeName);
            continue;
        }
        Coord3D position;
        position.x = static_cast<Real>(atof(order.at(1).c_str()));
        position.y = static_cast<Real>(atof(order.at(2).c_str()));
        position.z = TheTerrainLogic ? TheTerrainLogic->getGroundHeight(position.x, position.y) : 0.0f;
        std::cerr << std::format("TEST_MAP guard frame={:d} object={:d} x={:.1f} y={:.1f} mode={}\n",
                                 frame,
                                 UnsignedInt(object->getID()),
                                 position.x,
                                 position.y,
                                 modeName);
        this->selectForOrder(*object);
        GameMessage* message = TheMessageStream->appendMessage(GameMessage::MSG_DO_GUARD_POSITION);
        message->appendLocationArgument(position);
        message->appendIntegerArgument(guardMode.value());
    }
}
