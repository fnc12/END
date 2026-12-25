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

#include "Common/TestMapAttackOrders.h"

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

TestMapAttackOrders::TestMapAttackOrders(const AsciiString& attack,
                                         const AsciiString& attackGround,
                                         const TestMapListParser& testMapListParser) :
    attack(attack),
    attackGround(attackGround),
    testMapListParser(testMapListParser) {}

std::string_view TestMapAttackOrders::canAttackName(CanAttackResult canAttackResult) const {
    switch (canAttackResult) {
        case ATTACKRESULT_NOT_POSSIBLE:
            return "not_possible";
        case ATTACKRESULT_INVALID_SHOT:
            return "invalid_shot";
        case ATTACKRESULT_POSSIBLE_AFTER_MOVING:
            return "possible_after_moving";
        case ATTACKRESULT_POSSIBLE:
            return "possible";
        default:
            return "unknown";
    }
}

void TestMapAttackOrders::selectForOrder(const Object& object) const {
    if (TheInGameUI != nullptr && object.getDrawable() != nullptr) {
        TheInGameUI->deselectAllDrawables();
        TheInGameUI->selectDrawable(object.getDrawable());
    }
    GameMessage* selection = TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
    selection->appendBooleanArgument(TRUE);
    selection->appendObjectIDArgument(object.getID());
}

void TestMapAttackOrders::send(UnsignedInt frame) const {
    for (const std::vector<std::string>& order: this->testMapListParser.orders(this->attack.str())) {
        if ((order.size() != 3 && order.size() != 4) || static_cast<UnsignedInt>(atoi(order.at(2).c_str())) != frame) {
            continue;
        }
        // A fourth field "force": the Ctrl click, a force attack (MSG_DO_FORCE_ATTACK_OBJECT), on a neutral or own object too.
        const Bool forced = order.size() == 4 && order.at(3) == "force";
        Object* object = TheScriptEngine ? TheScriptEngine->getUnitNamed(AsciiString(order.at(0).c_str())) : nullptr;
        Object* target = TheScriptEngine ? TheScriptEngine->getUnitNamed(AsciiString(order.at(1).c_str())) : nullptr;
        if (object == nullptr || target == nullptr) {
            std::cerr << std::format("TEST_MAP error: -testMapAttack '{},{}': no such object or target\n",
                                     order.at(0).c_str(),
                                     order.at(1).c_str());
            continue;
        }
        const CanAttackResult canAttack =
            object->getAbleToAttackSpecificObject(forced ? ATTACK_NEW_TARGET_FORCED : ATTACK_NEW_TARGET,
                                                  target,
                                                  CMD_FROM_PLAYER);
        std::cerr << std::format("TEST_MAP attack frame={:d} object={:d} target={:d} forced={} can_attack={}\n",
                                 frame,
                                 UnsignedInt(object->getID()),
                                 UnsignedInt(target->getID()),
                                 forced ? "yes" : "no",
                                 this->canAttackName(canAttack).data());
        this->selectForOrder(*object);
        GameMessage* message = TheMessageStream->appendMessage(forced ? GameMessage::MSG_DO_FORCE_ATTACK_OBJECT
                                                                      : GameMessage::MSG_DO_ATTACK_OBJECT);
        message->appendObjectIDArgument(target->getID());
    }
    for (const std::vector<std::string>& order: this->testMapListParser.orders(this->attackGround.str())) {
        if (order.size() != 4 || static_cast<UnsignedInt>(atoi(order.at(3).c_str())) != frame) {
            continue;
        }
        Object* object = TheScriptEngine ? TheScriptEngine->getUnitNamed(AsciiString(order.at(0).c_str())) : nullptr;
        if (object == nullptr) {
            std::cerr << std::format("TEST_MAP error: -testMapAttackGround '{}': no such object\n",
                                     order.at(0).c_str());
            continue;
        }
        Coord3D position;
        position.x = static_cast<Real>(atof(order.at(1).c_str()));
        position.y = static_cast<Real>(atof(order.at(2).c_str()));
        position.z = TheTerrainLogic ? TheTerrainLogic->getGroundHeight(position.x, position.y) : 0.0f;
        const CanAttackResult canAttack =
            object->getAbleToUseWeaponAgainstTarget(ATTACK_NEW_TARGET, nullptr, &position, CMD_FROM_PLAYER);
        std::cerr << std::format(
            "TEST_MAP attack_ground frame={:d} object={:d} x={:.1f} y={:.1f} z={:.1f} can_attack={}\n",
            frame,
            UnsignedInt(object->getID()),
            position.x,
            position.y,
            position.z,
            this->canAttackName(canAttack).data());
        this->selectForOrder(*object);
        GameMessage* message = TheMessageStream->appendMessage(GameMessage::MSG_DO_FORCE_ATTACK_GROUND);
        message->appendLocationArgument(position);
    }
}
