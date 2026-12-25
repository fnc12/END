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

#include "GameNetwork/LobbySlotComboItems.h"

#include "Common/PlayerTemplate.h"
#include "GameClient/ChallengeGenerals.h"
#include "GameNetwork/GameInfo.h"
#include "GameNetwork/LobbySlotRules.h"

#include <set>

LobbySlotComboItems::LobbySlotComboItems(const PlayerTemplateStore& playerTemplateStore,
                                         const ChallengeGenerals* challengeGenerals,
                                         const LobbySlotRules& lobbySlotRules)
    : playerTemplateStore(playerTemplateStore), challengeGenerals(challengeGenerals), lobbySlotRules(lobbySlotRules) {}

std::vector<Int>
LobbySlotComboItems::playerTemplateItems(const GameInfo& gameInfo, Int slotIndex, Bool allowObservers) const {
    std::vector<Int> items;
    if (this->lobbySlotRules.allowsPlayerTemplate(slotIndex, PLAYERTEMPLATE_RANDOM)) {
        items.push_back(PLAYERTEMPLATE_RANDOM);
    }
    std::set<AsciiString> seenSides;
    for (Int index = 0; index < this->playerTemplateStore.getPlayerTemplateCount(); ++index) {
        const PlayerTemplate* playerTemplate = this->playerTemplateStore.getNthPlayerTemplate(index);
        if (playerTemplate == nullptr) {
            continue;
        }
        if (playerTemplate->getStartingBuilding().isEmpty()) {
            continue;
        }
        if (gameInfo.oldFactionsOnly() && !playerTemplate->isOldFaction()) {
            continue;
        }
        // Prevent players from selecting the disabled Generals for use.
        // This is also enforced at game loading (GameLogic.cpp and UserPreferences.cpp).
        // The Boss General is never one a multiplayer player may choose.
        const GeneralPersona* general = this->challengeGenerals != nullptr
                                            ? this->challengeGenerals->getGeneralByTemplateName(playerTemplate->getName())
                                            : nullptr;
        const Bool startsLocked = (general != nullptr && !general->isStartingEnabled()) ||
                                  playerTemplate->getName().compareNoCase("FactionBossGeneral") == 0;
        if (startsLocked) {
            continue;
        }
        AsciiString side;
        side.format("SIDE:%s", playerTemplate->getSide().str());
        if (seenSides.find(side) != seenSides.end()) {
            continue;
        }
        seenSides.insert(side);
        if (this->lobbySlotRules.allowsPlayerTemplate(slotIndex, index)) {
            items.push_back(index);
        }
    }
    if (allowObservers && this->lobbySlotRules.allowsPlayerTemplate(slotIndex, PLAYERTEMPLATE_OBSERVER)) {
        items.push_back(PLAYERTEMPLATE_OBSERVER);
    }
    return items;
}

std::vector<Int> LobbySlotComboItems::teamItems(Int slotIndex) const {
    std::vector<Int> items;
    for (Int teamNumber = -1; teamNumber < MAX_SLOTS / 2; ++teamNumber) {
        if (this->lobbySlotRules.allowsTeam(slotIndex, teamNumber)) {
            items.push_back(teamNumber);
        }
    }
    return items;
}
