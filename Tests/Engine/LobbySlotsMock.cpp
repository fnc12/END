#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "LobbySlotsMock.h"

SlotState LobbySlotsMock::getState(Int slotIndex) const {
    this->calls.push_back(GetStateCall{slotIndex});
    return this->states.at(slotIndex);
}

void LobbySlotsMock::setState(Int slotIndex, SlotState slotState) {
    this->calls.push_back(SetStateCall{slotIndex, slotState});
    this->states.at(slotIndex) = slotState;
}

Int LobbySlotsMock::getPlayerTemplate(Int slotIndex) const {
    this->calls.push_back(GetPlayerTemplateCall{slotIndex});
    return this->playerTemplates.at(slotIndex);
}

void LobbySlotsMock::setPlayerTemplate(Int slotIndex, Int playerTemplate) {
    this->calls.push_back(SetPlayerTemplateCall{slotIndex, playerTemplate});
    this->playerTemplates.at(slotIndex) = playerTemplate;
}

Int LobbySlotsMock::getTeamNumber(Int slotIndex) const {
    this->calls.push_back(GetTeamNumberCall{slotIndex});
    return this->teamNumbers.at(slotIndex);
}

void LobbySlotsMock::setTeamNumber(Int slotIndex, Int teamNumber) {
    this->calls.push_back(SetTeamNumberCall{slotIndex, teamNumber});
    this->teamNumbers.at(slotIndex) = teamNumber;
}

Int LobbySlotsMock::getStartPosition(Int slotIndex) const {
    this->calls.push_back(GetStartPositionCall{slotIndex});
    return this->startPositions.at(slotIndex);
}

void LobbySlotsMock::setStartPosition(Int slotIndex, Int startPosition) {
    this->calls.push_back(SetStartPositionCall{slotIndex, startPosition});
    this->startPositions.at(slotIndex) = startPosition;
}

Bool LobbySlotsMock::hasDedicatedHost() const {
    this->calls.push_back(HasDedicatedHostCall{});
    return this->dedicatedHost;
}
