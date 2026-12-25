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

#include "Common/TestMapResultReport.h"

#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/TestMapPlayerName.h"
#include "GameLogic/VictoryConditions.h"

#include <format>
#include <iostream>

TestMapResultReport::TestMapResultReport(const TestMapPlayerName& testMapPlayerName) :
    testMapPlayerName(testMapPlayerName) {}

Bool TestMapResultReport::isDecided() const {
    return TheVictoryConditions != nullptr && TheVictoryConditions->getEndFrame() > 0;
}

std::string TestMapResultReport::line(const std::vector<std::string>& winnerNames, UnsignedInt frame) const {
    if (winnerNames.empty()) {
        return std::format("TEST_MAP result draw frame={:d}\n", frame);
    }
    std::string winners;
    for (const std::string& winnerName: winnerNames) {
        if (!winners.empty()) {
            winners.push_back(';');
        }
        winners.append(winnerName);
    }
    return std::format("TEST_MAP result winner={} frame={:d}\n", winners, frame);
}

void TestMapResultReport::print(UnsignedInt frame) const {
    std::vector<std::string> winnerNames;
    if (!this->isDecided()) {
        std::cerr << this->line(winnerNames, frame);
        return;
    }
    if (ThePlayerList != nullptr) {
        for (Int playerIndex = 0; playerIndex < ThePlayerList->getPlayerCount(); ++playerIndex) {
            Player* player = ThePlayerList->getNthPlayer(playerIndex);
            if (player != nullptr && TheVictoryConditions->hasAchievedVictory(player)) {
                winnerNames.emplace_back(this->testMapPlayerName.of(player).str());
            }
        }
    }
    std::cerr << this->line(winnerNames, TheVictoryConditions->getEndFrame());
}
