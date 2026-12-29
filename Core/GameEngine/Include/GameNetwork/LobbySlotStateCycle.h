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

#pragma once

#include "GameNetwork/GameInfo.h"

class LobbySlotRules;

// Which states a right click on a lobby slot's player list steps through (GameNetwork/LobbySlotComboBoxes.h): a
// computer's difficulties (Easy, Medium, Hard, then Easy again) and an empty slot's Open and Closed. A right click
// never turns one kind into the other: it seats no computer in an empty slot and removes none (the left button's list
// still does both), and a human's slot is left alone (from it the list offers only to open or close the slot, which
// would remove the player). Only states the map's slot rules offer the slot (LobbySlotRules::allowsState).
class LobbySlotStateCycle {
  public:
    explicit LobbySlotStateCycle(const LobbySlotRules& lobbySlotRules);

    // A right click on the list of the slot, now in currentState, may pick nextState.
    bool offers(Int slotIndex, SlotState currentState, SlotState nextState) const;

  private:
    bool isComputer(SlotState slotState) const;

    bool isEmpty(SlotState slotState) const;

    const LobbySlotRules& lobbySlotRules;
};
