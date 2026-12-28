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

#include "GameNetwork/LobbySlotRules.h"

#include "GameNetwork/LobbySlots.h"
#include "GameNetwork/PlayerTemplateIndexes.h"
#include "end_map/slot_rule_values.h"

#include <charconv>
#include <format>
#include <ranges>

using end_map::MapSlotRow;
using end_map::SlotRuleValues;

LobbySlotRules::LobbySlotRules(std::span<const MapSlotRow> mapSlots,
                               const PlayerTemplateIndexes& playerTemplateIndexes) :
    mapSlots(mapSlots), playerTemplateIndexes(playerTemplateIndexes) {}

Bool LobbySlotRules::hasRules() const {
    return !this->mapSlots.empty();
}

std::optional<std::string> LobbySlotRules::findHostingProblem(Bool dedicatedHost) const {
    if (!this->hasRules()) {
        return std::nullopt;
    }
    const std::string_view firstController = this->mapSlots.front().controller;
    if (firstController != SlotRuleValues::humanController && firstController != SlotRuleValues::anyController) {
        return std::string("The map's slot 1 is not one a human may take, and the lobby seats the host there.");
    }
    if (dedicatedHost) {
        return std::string("A dedicated host cannot host a map with slot rules.");
    }
    return std::nullopt;
}

void LobbySlotRules::setUpSlots(LobbySlots& lobbySlots) const {
    if (!this->hasRules()) {
        return;
    }
    for (Int slotIndex = 0; slotIndex < MAX_SLOTS; ++slotIndex) {
        const SlotState slotState = lobbySlots.getState(slotIndex);
        if (slotState == SLOT_PLAYER) {
            continue;
        }
        const MapSlotRow* mapSlotRow = this->findMapSlotRow(slotIndex);
        if (mapSlotRow == nullptr) {
            if (slotState != SLOT_CLOSED) {
                lobbySlots.setState(slotIndex, SLOT_CLOSED);
            }
            continue;
        }
        if (mapSlotRow->controller != SlotRuleValues::anyController && !this->keepsSetUpState(*mapSlotRow, slotState)) {
            lobbySlots.setState(slotIndex, this->defaultState(*mapSlotRow));
        }
    }
    this->keepSlotsWithinRules(lobbySlots);
}

void LobbySlotRules::keepSlotsWithinRules(LobbySlots& lobbySlots) const {
    if (!this->hasRules()) {
        return;
    }
    for (Int slotIndex = 0; slotIndex < MAX_SLOTS; ++slotIndex) {
        const SlotState slotState = lobbySlots.getState(slotIndex);
        const MapSlotRow* mapSlotRow = this->findMapSlotRow(slotIndex);
        if (mapSlotRow == nullptr) {
            if (slotState != SLOT_CLOSED && slotState != SLOT_PLAYER) {
                lobbySlots.setState(slotIndex, SLOT_CLOSED);
            }
            continue;
        }
        if (slotState != SLOT_PLAYER && !this->allowsState(slotIndex, slotState)) {
            lobbySlots.setState(slotIndex, this->defaultState(*mapSlotRow));
        }
        const SlotState keptState = lobbySlots.getState(slotIndex);
        if (keptState != SLOT_PLAYER && !this->isComputerState(keptState)) {
            continue;
        }
        const Int playerTemplate = lobbySlots.getPlayerTemplate(slotIndex);
        if (mapSlotRow->factionHidden) {
            const std::optional<Int> firstPlayerTemplate =
                this->playerTemplateIndexes.findPlayerTemplateIndex(this->firstListItem(mapSlotRow->factions));
            if (firstPlayerTemplate.has_value() && *firstPlayerTemplate != playerTemplate) {
                lobbySlots.setPlayerTemplate(slotIndex, *firstPlayerTemplate);
            }
        } else if (!this->allowsPlayerTemplate(slotIndex, playerTemplate)) {
            lobbySlots.setPlayerTemplate(slotIndex, PLAYERTEMPLATE_RANDOM);
        }
        if (!this->allowsTeam(slotIndex, lobbySlots.getTeamNumber(slotIndex))) {
            const Int firstTeamNumber = std::stoi(std::string(this->firstListItem(mapSlotRow->teams))) - 1;
            lobbySlots.setTeamNumber(slotIndex, firstTeamNumber);
        }
        if (!this->allowsStartPosition(slotIndex, lobbySlots.getStartPosition(slotIndex))) {
            lobbySlots.setStartPosition(slotIndex, -1);
        }
    }
}

Bool LobbySlotRules::allowsState(Int slotIndex, SlotState slotState) const {
    if (!this->hasRules()) {
        return TRUE;
    }
    const MapSlotRow* mapSlotRow = this->findMapSlotRow(slotIndex);
    if (mapSlotRow == nullptr) {
        return slotState == SLOT_CLOSED;
    }
    const Bool locked = mapSlotRow->controllerLocked;
    if (this->isComputerState(slotState)) {
        if (locked && mapSlotRow->controller == SlotRuleValues::humanController) {
            return FALSE;
        }
        return !mapSlotRow->difficultyLocked || slotState == this->difficultyState(mapSlotRow->difficulty);
    }
    if (slotState == SLOT_CLOSED) {
        return !locked;
    }
    // Open, or a human in it.
    return !locked || !this->isComputerController(*mapSlotRow);
}

Bool LobbySlotRules::isControllerLocked(Int slotIndex) const {
    if (!this->hasRules()) {
        return FALSE;
    }
    const MapSlotRow* mapSlotRow = this->findMapSlotRow(slotIndex);
    if (mapSlotRow == nullptr) {
        return TRUE;
    }
    if (!mapSlotRow->controllerLocked) {
        return FALSE;
    }
    return !this->isComputerController(*mapSlotRow) || mapSlotRow->difficultyLocked;
}

Bool LobbySlotRules::isMapControlled(Int slotIndex) const {
    const MapSlotRow* mapSlotRow = this->findMapSlotRow(slotIndex);
    return mapSlotRow != nullptr && mapSlotRow->controller == SlotRuleValues::mapController;
}

Bool LobbySlotRules::isFactionHidden(Int slotIndex) const {
    const MapSlotRow* mapSlotRow = this->findMapSlotRow(slotIndex);
    return mapSlotRow != nullptr && mapSlotRow->factionHidden;
}

Bool LobbySlotRules::allowsPlayerTemplate(Int slotIndex, Int playerTemplate) const {
    if (!this->hasRules()) {
        return TRUE;
    }
    const MapSlotRow* mapSlotRow = this->findMapSlotRow(slotIndex);
    if (playerTemplate == PLAYERTEMPLATE_RANDOM) {
        return mapSlotRow == nullptr || !mapSlotRow->factionHidden;
    }
    if (mapSlotRow == nullptr || playerTemplate == PLAYERTEMPLATE_OBSERVER) {
        return FALSE;
    }
    if (mapSlotRow->factions.empty()) {
        return TRUE;
    }
    for (const auto faction: std::views::split(std::string_view(mapSlotRow->factions), SlotRuleValues::listSeparator)) {
        const std::string_view factionName(faction.begin(), faction.end());
        if (this->playerTemplateIndexes.findPlayerTemplateIndex(factionName) == playerTemplate) {
            return TRUE;
        }
    }
    return FALSE;
}

Bool LobbySlotRules::allowsTeam(Int slotIndex, Int teamNumber) const {
    if (!this->hasRules()) {
        return TRUE;
    }
    const MapSlotRow* mapSlotRow = this->findMapSlotRow(slotIndex);
    if (mapSlotRow == nullptr) {
        return teamNumber == -1;
    }
    if (mapSlotRow->teams.empty()) {
        return TRUE;
    }
    return teamNumber >= 0 && this->listContains(mapSlotRow->teams, std::to_string(teamNumber + 1));
}

Bool LobbySlotRules::allowsStartPosition(Int slotIndex, Int startPosition) const {
    if (!this->hasRules() || startPosition < 0) {
        return TRUE;
    }
    const MapSlotRow* mapSlotRow = this->findMapSlotRow(slotIndex);
    if (mapSlotRow == nullptr || mapSlotRow->startPositions == SlotRuleValues::noStartPosition) {
        return FALSE;
    }
    if (mapSlotRow->startPositions.empty()) {
        return TRUE;
    }
    return this->listContains(mapSlotRow->startPositions, std::to_string(startPosition + 1));
}

Bool LobbySlotRules::takesStartPosition(Int slotIndex) const {
    const MapSlotRow* mapSlotRow = this->findMapSlotRow(slotIndex);
    return mapSlotRow == nullptr || mapSlotRow->startPositions != SlotRuleValues::noStartPosition;
}

Bool LobbySlotRules::givesStartingObjects(Int slotIndex) const {
    const MapSlotRow* mapSlotRow = this->findMapSlotRow(slotIndex);
    return mapSlotRow == nullptr || mapSlotRow->startingObjects != SlotRuleValues::noStartingObjects;
}

std::optional<UnsignedInt> LobbySlotRules::findStartingMoney(Int slotIndex) const {
    const MapSlotRow* mapSlotRow = this->findMapSlotRow(slotIndex);
    if (mapSlotRow == nullptr || mapSlotRow->startingMoney.empty()) {
        return std::nullopt;
    }
    // The map file's checker took only numbers from 0 to SlotRuleValues::maximumStartingMoney.
    const std::string_view startingMoney = mapSlotRow->startingMoney;
    UnsignedInt amount = 0;
    const char* const end = startingMoney.data() + startingMoney.size();
    const auto [parsedEnd, error] = std::from_chars(startingMoney.data(), end, amount);
    if (error != std::errc() || parsedEnd != end) {
        return std::nullopt;
    }
    return amount;
}

std::optional<std::string> LobbySlotRules::findSetupProblem(const LobbySlots& lobbySlots) const {
    if (!this->hasRules()) {
        return std::nullopt;
    }
    if (std::optional<std::string> hostingProblem = this->findHostingProblem(lobbySlots.hasDedicatedHost())) {
        return hostingProblem;
    }
    for (Int slotIndex = 0; slotIndex < MAX_SLOTS; ++slotIndex) {
        const Int slotNumber = slotIndex + 1;
        const SlotState slotState = lobbySlots.getState(slotIndex);
        const MapSlotRow* mapSlotRow = this->findMapSlotRow(slotIndex);
        if (mapSlotRow == nullptr) {
            if (slotState != SLOT_CLOSED && slotState != SLOT_OPEN) {
                return std::format("The map has {} slots; slot {} must stay closed.",
                                   this->mapSlots.size(),
                                   slotNumber);
            }
            continue;
        }
        if (!this->allowsState(slotIndex, slotState)) {
            if (this->isComputerController(*mapSlotRow) && mapSlotRow->controllerLocked) {
                if (mapSlotRow->difficultyLocked) {
                    return std::format("The map's slot {} must be a computer of {} difficulty.",
                                       slotNumber,
                                       mapSlotRow->difficulty);
                }
                return std::format("The map's slot {} must be a computer.", slotNumber);
            }
            if (this->isComputerState(slotState)) {
                if (mapSlotRow->difficultyLocked) {
                    return std::format("The map's slot {} takes a computer of {} difficulty only.",
                                       slotNumber,
                                       mapSlotRow->difficulty);
                }
                return std::format("The map's slot {} is for a human.", slotNumber);
            }
            return std::format("The map's slot {} cannot be closed.", slotNumber);
        }
        if (slotState != SLOT_PLAYER && !this->isComputerState(slotState)) {
            continue;
        }
        if (!this->allowsPlayerTemplate(slotIndex, lobbySlots.getPlayerTemplate(slotIndex))) {
            return std::format("The map's slot {} does not offer this faction.", slotNumber);
        }
        const Int teamNumber = lobbySlots.getTeamNumber(slotIndex);
        if (!this->allowsTeam(slotIndex, teamNumber)) {
            if (teamNumber < 0) {
                return std::format("The map's slot {} must be in a team.", slotNumber);
            }
            return std::format("The map's slot {} does not offer team {}.", slotNumber, teamNumber + 1);
        }
        const Int startPosition = lobbySlots.getStartPosition(slotIndex);
        if (!this->allowsStartPosition(slotIndex, startPosition)) {
            return std::format("The map's slot {} does not offer start position {}.", slotNumber, startPosition + 1);
        }
    }
    return std::nullopt;
}

const MapSlotRow* LobbySlotRules::findMapSlotRow(Int slotIndex) const {
    if (slotIndex < 0 || static_cast<size_t>(slotIndex) >= this->mapSlots.size()) {
        return nullptr;
    }
    // std::span has no at() before C++26; the index is checked above.
    return &this->mapSlots[static_cast<size_t>(slotIndex)];
}

Bool LobbySlotRules::isComputerController(const MapSlotRow& mapSlotRow) const {
    return mapSlotRow.controller == SlotRuleValues::computerController ||
           mapSlotRow.controller == SlotRuleValues::mapController;
}

Bool LobbySlotRules::keepsSetUpState(const MapSlotRow& mapSlotRow, SlotState slotState) const {
    if (!this->isComputerController(mapSlotRow)) {
        return slotState == SLOT_OPEN;
    }
    // A computer with the map's difficulty given starts at it; without one, any computer stays.
    if (mapSlotRow.difficulty.empty()) {
        return this->isComputerState(slotState);
    }
    return slotState == this->defaultState(mapSlotRow);
}

SlotState LobbySlotRules::defaultState(const MapSlotRow& mapSlotRow) const {
    if (this->isComputerController(mapSlotRow)) {
        return this->difficultyState(mapSlotRow.difficulty);
    }
    return SLOT_OPEN;
}

SlotState LobbySlotRules::difficultyState(std::string_view difficulty) const {
    if (difficulty == SlotRuleValues::mediumDifficulty) {
        return SLOT_MED_AI;
    }
    if (difficulty == SlotRuleValues::hardDifficulty) {
        return SLOT_BRUTAL_AI;
    }
    // Easy, and the lobby's own default for a computer the rules give no difficulty.
    return SLOT_EASY_AI;
}

Bool LobbySlotRules::isComputerState(SlotState slotState) const {
    return slotState == SLOT_EASY_AI || slotState == SLOT_MED_AI || slotState == SLOT_BRUTAL_AI;
}

std::string_view LobbySlotRules::firstListItem(std::string_view list) const {
    return list.substr(0, list.find(SlotRuleValues::listSeparator));
}

Bool LobbySlotRules::listContains(std::string_view list, std::string_view item) const {
    for (const auto listItem: std::views::split(list, SlotRuleValues::listSeparator)) {
        if (std::string_view(listItem.begin(), listItem.end()) == item) {
            return TRUE;
        }
    }
    return FALSE;
}
