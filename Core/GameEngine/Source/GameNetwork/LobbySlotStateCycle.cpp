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

#include "GameNetwork/LobbySlotStateCycle.h"

#include "GameNetwork/LobbySlotRules.h"

LobbySlotStateCycle::LobbySlotStateCycle(const LobbySlotRules& lobbySlotRules) : lobbySlotRules(lobbySlotRules) {}

bool LobbySlotStateCycle::offers(Int slotIndex, SlotState currentState, SlotState nextState) const {
    const bool sameKind = (this->isComputer(currentState) && this->isComputer(nextState)) ||
                          (this->isEmpty(currentState) && this->isEmpty(nextState));
    return sameKind && this->lobbySlotRules.allowsState(slotIndex, nextState);
}

bool LobbySlotStateCycle::isComputer(SlotState slotState) const {
    return slotState == SLOT_EASY_AI || slotState == SLOT_MED_AI || slotState == SLOT_BRUTAL_AI;
}

bool LobbySlotStateCycle::isEmpty(SlotState slotState) const {
    return slotState == SLOT_OPEN || slotState == SLOT_CLOSED;
}
