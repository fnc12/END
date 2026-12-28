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

#include "Common/TestMapPlayerReport.h"

#include "Common/GameCommon.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/PlayerTemplate.h"
#include "Common/Radar.h"
#include "Common/TestMapPlayerName.h"
#include "GameNetwork/GameInfo.h"

#include <format>
#include <iostream>

TestMapPlayerReport::TestMapPlayerReport(const TestMapPlayerName& testMapPlayerName) :
    testMapPlayerName(testMapPlayerName) {}

std::string_view TestMapPlayerReport::difficultyName(Bool computer, Int difficulty) const {
    if (!computer) {
        return "-";
    }
    switch (difficulty) {
        case DIFFICULTY_EASY:
            return "easy";
        case DIFFICULTY_NORMAL:
            return "medium";
        case DIFFICULTY_HARD:
            return "hard";
        default:
            return "-";
    }
}

std::string_view TestMapPlayerReport::aiName(bool computer, bool skirmishAI) const {
    if (!computer) {
        return "-";
    }
    if (skirmishAI) {
        return "AISkirmishPlayer";
    }
    return "AIPlayer";
}

std::string TestMapPlayerReport::teamName(Int teamNumber) const {
    if (teamNumber < 0) {
        return "-";
    }
    return std::to_string(teamNumber + 1);
}

std::string TestMapPlayerReport::startPositionName(Int startPosition) const {
    if (startPosition < 0) {
        return "-";
    }
    return std::to_string(startPosition + 1);
}

void TestMapPlayerReport::print() const {
    if (ThePlayerList == nullptr) {
        return;
    }
    for (Int playerIndex = 0; playerIndex < ThePlayerList->getPlayerCount(); ++playerIndex) {
        const Int slotIndex = ThePlayerList->getSlotIndex(playerIndex);
        Player* player = ThePlayerList->getNthPlayer(playerIndex);
        if (player == nullptr || slotIndex < 0) {
            continue;
        }
        const GameSlot* gameSlot = TheGameInfo != nullptr ? TheGameInfo->getConstSlot(slotIndex) : nullptr;
        const PlayerTemplate* playerTemplate = player->getPlayerTemplate();
        const Bool computer = player->getPlayerType() == PLAYER_COMPUTER;
        std::cerr << std::format("TEST_MAP slot index={:d} player_index={:d} player_name={} faction={} controller={} "
                                 "difficulty={} ai={} team={} local={}\n",
                                 slotIndex,
                                 playerIndex,
                                 this->testMapPlayerName.of(player).str(),
                                 playerTemplate != nullptr ? playerTemplate->getName().str() : "-",
                                 computer ? "computer" : "human",
                                 this->difficultyName(computer, player->getPlayerDifficulty()),
                                 this->aiName(computer, player->isSkirmishAIPlayer()),
                                 this->teamName(gameSlot != nullptr ? gameSlot->getTeamNumber() : -1),
                                 player->isLocalPlayer() ? "yes" : "no");
        std::cerr << std::format("TEST_MAP slot_start index={:d} start={}\n",
                                 slotIndex,
                                 this->startPositionName(gameSlot != nullptr ? gameSlot->getStartPos() : -1));
        // What the player starts with: its money (the lobby's or its slot's by the map's slot rules), its rank and
        // general's points.
        std::cerr << std::format("TEST_MAP slot_money index={:d} money={:d} rank={:d} general_points={:d}\n",
                                 slotIndex,
                                 player->getMoney()->countMoney(),
                                 player->getRankLevel(),
                                 player->getSciencePurchasePoints());
        std::cerr << std::format("TEST_MAP slot_radar index={:d} radar={}\n",
                                 slotIndex,
                                 this->showsRadar(*player) ? "yes" : "no");
    }
}

bool TestMapPlayerReport::showsRadar(const Player& player) const {
    if (TheRadar == nullptr) {
        return false;
    }
    const Int playerIndex = player.getPlayerIndex();
    return TheRadar->isRadarForced(playerIndex) || (!TheRadar->isRadarHidden(playerIndex) && player.hasRadar());
}
