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

#include "GameNetwork/GameStartSlotRules.h"

#include "GameNetwork/LobbySlotRules.h"
#include "GameNetwork/LobbySlots.h"

#include <format>

GameStartSlotRules::GameStartSlotRules(const LobbySlotRules& lobbySlotRules) : lobbySlotRules(lobbySlotRules) {}

std::optional<std::string> GameStartSlotRules::findStartProblem(const LobbySlots& lobbySlots,
                                                                std::span<const Int> randomPlayerTemplates) const {
    if (!this->lobbySlotRules.hasRules()) {
        return std::nullopt;
    }
    if (std::optional<std::string> setupProblem = this->lobbySlotRules.findSetupProblem(lobbySlots)) {
        return setupProblem;
    }
    for (Int slotIndex = 0; slotIndex < MAX_SLOTS; ++slotIndex) {
        if (!this->isPlayed(lobbySlots, slotIndex) ||
            lobbySlots.getPlayerTemplate(slotIndex) != PLAYERTEMPLATE_RANDOM) {
            continue;
        }
        if (this->findRandomPlayerTemplates(slotIndex, randomPlayerTemplates).empty()) {
            return std::format("The map's slot {} offers no faction of this game to pick at random.", slotIndex + 1);
        }
    }
    return std::nullopt;
}

std::vector<Int> GameStartSlotRules::findRandomPlayerTemplates(Int slotIndex,
                                                               std::span<const Int> randomPlayerTemplates) const {
    std::vector<Int> slotPlayerTemplates;
    for (const Int playerTemplate: randomPlayerTemplates) {
        if (this->lobbySlotRules.allowsPlayerTemplate(slotIndex, playerTemplate)) {
            slotPlayerTemplates.push_back(playerTemplate);
        }
    }
    return slotPlayerTemplates;
}

Bool GameStartSlotRules::placesStartingObjects(Int slotIndex, Int startPosition) const {
    return startPosition >= 0 && this->lobbySlotRules.givesStartingObjects(slotIndex);
}

bool GameStartSlotRules::drivesWithSkirmishAI(Int slotIndex) const {
    return !this->lobbySlotRules.isMapControlled(slotIndex);
}

Int GameStartSlotRules::findCameraStartPosition(Int localSlotIndex, const LobbySlots& lobbySlots) const {
    if (this->lobbySlotRules.takesStartPosition(localSlotIndex)) {
        return lobbySlots.getStartPosition(localSlotIndex);
    }
    const Int teamNumber = lobbySlots.getTeamNumber(localSlotIndex);
    if (teamNumber < 0) {
        return -1;
    }
    for (Int slotIndex = 0; slotIndex < MAX_SLOTS; ++slotIndex) {
        if (slotIndex == localSlotIndex || !this->isPlayed(lobbySlots, slotIndex) ||
            lobbySlots.getTeamNumber(slotIndex) != teamNumber) {
            continue;
        }
        if (const Int startPosition = lobbySlots.getStartPosition(slotIndex); startPosition >= 0) {
            return startPosition;
        }
    }
    return -1;
}

Bool GameStartSlotRules::isPlayed(const LobbySlots& lobbySlots, Int slotIndex) const {
    const SlotState slotState = lobbySlots.getState(slotIndex);
    return slotState == SLOT_PLAYER || slotState == SLOT_EASY_AI || slotState == SLOT_MED_AI ||
           slotState == SLOT_BRUTAL_AI;
}
