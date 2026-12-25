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

#define DEFINE_DEATH_NAMES

#include "Common/TestMapKillOrders.h"

#include "Common/TestMapListParser.h"
#include "Common/ThingTemplate.h"
#include "GameLogic/Damage.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/ScriptEngine.h"

#include <cstdlib>
#include <format>
#include <iostream>
#include <string>
#include <vector>

TestMapKillOrders::TestMapKillOrders(const AsciiString& kill, const TestMapListParser& testMapListParser) :
    kill(kill),
    testMapListParser(testMapListParser) {}

Int TestMapKillOrders::deathTypeOf(std::string_view deathName) const {
    Int deathType = 0;
    while (deathType < DEATH_NUM_TYPES && std::string_view(TheDeathNames[deathType]) != deathName) {
        ++deathType;
    }
    return deathType;
}

void TestMapKillOrders::send(UnsignedInt frame) const {
    for (const std::vector<std::string>& order: this->testMapListParser.orders(this->kill.str())) {
        if (order.size() != 3 || static_cast<UnsignedInt>(atoi(order.at(2).c_str())) != frame) {
            continue;
        }
        const Int deathType = this->deathTypeOf(order.at(1));
        Object* object = TheScriptEngine ? TheScriptEngine->getUnitNamed(AsciiString(order.at(0).c_str())) : nullptr;
        // Not a name: the first object of the template of that name (a unit the game built).
        if (object == nullptr) {
            for (Object* candidate = TheGameLogic->getFirstObject(); candidate != nullptr;
                 candidate = candidate->getNextObject()) {
                if (candidate->getTemplate()->getName() == order.at(0).c_str()) {
                    object = candidate;
                    break;
                }
            }
        }
        if (object == nullptr || deathType == DEATH_NUM_TYPES) {
            std::cerr << std::format("TEST_MAP error: -testMapKill '{},{}': no such object or death type\n",
                                     order.at(0),
                                     order.at(1));
            continue;
        }
        std::cerr << std::format("TEST_MAP kill frame={} name={} id={} template={} death={}\n",
                                 frame,
                                 order.at(0),
                                 UnsignedInt(object->getID()),
                                 object->getTemplate()->getName().str(),
                                 order.at(1));
#if RTS_ZEROHOUR
        object->kill(DAMAGE_UNRESISTABLE, static_cast<DeathType>(deathType));
#else
        object->kill();  // the base game's kill takes no death type
#endif
    }
}
