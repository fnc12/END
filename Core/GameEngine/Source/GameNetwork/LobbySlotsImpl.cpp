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

#include "GameNetwork/LobbySlotsImpl.h"

LobbySlotsImpl::LobbySlotsImpl(GameInfo& gameInfo) : gameInfo(gameInfo) {}

SlotState LobbySlotsImpl::getState(Int slotIndex) const {
    return this->gameInfo.getConstSlot(slotIndex)->getState();
}

void LobbySlotsImpl::setState(Int slotIndex, SlotState slotState) {
    GameSlot* gameSlot = this->gameInfo.getSlot(slotIndex);
    if (slotState == SLOT_EASY_AI || slotState == SLOT_MED_AI || slotState == SLOT_BRUTAL_AI) {
        gameSlot->setState(slotState);
        return;
    }
    // An open or closed slot is a new one, as GameInfo::adjustSlotsForMap makes them (a LAN slot drops its peer).
    GameSlot newGameSlot;
    newGameSlot.setState(slotState);
    this->gameInfo.setSlot(slotIndex, newGameSlot);
}

Int LobbySlotsImpl::getPlayerTemplate(Int slotIndex) const {
    return this->gameInfo.getConstSlot(slotIndex)->getPlayerTemplate();
}

void LobbySlotsImpl::setPlayerTemplate(Int slotIndex, Int playerTemplate) {
    this->gameInfo.getSlot(slotIndex)->setPlayerTemplate(playerTemplate);
}

Int LobbySlotsImpl::getTeamNumber(Int slotIndex) const {
    return this->gameInfo.getConstSlot(slotIndex)->getTeamNumber();
}

void LobbySlotsImpl::setTeamNumber(Int slotIndex, Int teamNumber) {
    this->gameInfo.getSlot(slotIndex)->setTeamNumber(teamNumber);
}

Int LobbySlotsImpl::getStartPosition(Int slotIndex) const {
    return this->gameInfo.getConstSlot(slotIndex)->getStartPos();
}

void LobbySlotsImpl::setStartPosition(Int slotIndex, Int startPosition) {
    this->gameInfo.getSlot(slotIndex)->setStartPos(startPosition);
}

Bool LobbySlotsImpl::hasDedicatedHost() const {
    return this->gameInfo.hasDedicatedHost();
}
