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

#include "Common/TestMapPurchaseScienceOrders.h"

#include "Common/MessageStream.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/Science.h"
#include "Common/TestMapListParser.h"

#include <cstdlib>
#include <format>
#include <iostream>
#include <string>
#include <vector>

TestMapPurchaseScienceOrders::TestMapPurchaseScienceOrders(const AsciiString& purchaseScience,
                                                           const TestMapListParser& testMapListParser) :
    purchaseScience(purchaseScience), testMapListParser(testMapListParser) {}

void TestMapPurchaseScienceOrders::send(UnsignedInt frame) const {
    for (const std::vector<std::string>& order: this->testMapListParser.orders(this->purchaseScience.str())) {
        if (order.size() != 2 || static_cast<UnsignedInt>(atoi(order.at(1).c_str())) != frame) {
            continue;
        }
        const Player* localPlayer = ThePlayerList != nullptr ? ThePlayerList->getLocalPlayer() : nullptr;
        const ScienceType science = TheScienceStore->getScienceFromInternalName(AsciiString(order.at(0).c_str()));
        if (localPlayer == nullptr || science == SCIENCE_INVALID) {
            std::cerr << std::format("TEST_MAP error: -testMapPurchaseScience '{}': no local player or no such science\n",
                                     order.at(0));
            continue;
        }
        std::cerr << std::format("TEST_MAP purchase_science frame={} science={} points={} capable={}\n",
                                 frame,
                                 order.at(0),
                                 localPlayer->getSciencePurchasePoints(),
                                 localPlayer->isCapableOfPurchasingScience(science) ? "yes" : "no");
        GameMessage* gameMessage = TheMessageStream->appendMessage(GameMessage::MSG_PURCHASE_SCIENCE);
        gameMessage->appendIntegerArgument(science);
    }
}
