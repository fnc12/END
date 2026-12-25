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

#include "PreRTS.h"

#include "Common/StartPositionTeam.h"

#include "Common/Dict.h"
#include "Common/NameKeyGenerator.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/StartPositionSideRule.h"
#include "Common/WellKnownKeys.h"
#include "GameNetwork/GameInfo.h"

#include <format>
#include <string_view>

StartPositionTeam::StartPositionTeam(const GameInfo* gameInfo,
                                     PlayerList& playerList,
                                     const StartPositionSideRule& startPositionSideRule) :
    gameInfo(gameInfo), playerList(playerList), startPositionSideRule(startPositionSideRule) {}

Team* StartPositionTeam::teamFor(Int startPosition, const Dict& mapObjectProperties) const {
    Player* player = this->playerAt(startPosition);
    if (player == nullptr) {
        return nullptr;
    }
    const AsciiString objectForSide = mapObjectProperties.getAsciiString(TheKey_objectForSide);
    const AsciiString playerSide = player->getSide();
    if (!this->startPositionSideRule.isCreatedFor(std::string_view(objectForSide.str(), objectForSide.getLength()),
                                                  std::string_view(playerSide.str(), playerSide.getLength()))) {
        return nullptr;
    }
    return player->getDefaultTeam();
}

Player* StartPositionTeam::playerAt(Int startPosition) const {
    if (this->gameInfo == nullptr) {
        return nullptr;
    }
    for (Int slotIndex = 0; slotIndex < MAX_SLOTS; ++slotIndex) {
        const GameSlot* gameSlot = this->gameInfo->getConstSlot(slotIndex);
        if (gameSlot == nullptr || !gameSlot->isOccupied() || gameSlot->getStartPos() != startPosition) {
            continue;
        }
        // the slot's player (startNewGame names them player<slot>)
        const std::string playerName = std::format("player{}", slotIndex);
        return this->playerList.findPlayerWithNameKey(NAMEKEY(playerName.c_str()));
    }
    return nullptr;
}
