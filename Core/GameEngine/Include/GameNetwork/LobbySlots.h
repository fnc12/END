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

#pragma once

#include "GameNetwork/GameInfo.h"

// The slots of a lobby's game as LobbySlotRules reads and changes them: each slot's state (open, closed, a computer
// of a difficulty, a human), faction (a PlayerTemplate index, PLAYERTEMPLATE_RANDOM or PLAYERTEMPLATE_OBSERVER),
// team (from 0, -1 for none) and start position (from 0, -1 for random). Slots 0 to MAX_SLOTS - 1.
class LobbySlots {
  public:
    virtual ~LobbySlots() = default;

    virtual SlotState getState(Int slotIndex) const = 0;

    // A state other than the slot's empties it first (no faction, team or start position) as GameSlot::setState does,
    // except from one computer difficulty to another.
    virtual void setState(Int slotIndex, SlotState slotState) = 0;

    virtual Int getPlayerTemplate(Int slotIndex) const = 0;

    virtual void setPlayerTemplate(Int slotIndex, Int playerTemplate) = 0;

    virtual Int getTeamNumber(Int slotIndex) const = 0;

    virtual void setTeamNumber(Int slotIndex, Int teamNumber) = 0;

    virtual Int getStartPosition(Int slotIndex) const = 0;

    virtual void setStartPosition(Int slotIndex, Int startPosition) = 0;

    // The game's slot 0 is a dedicated host (GameInfo::hasDedicatedHost), a peer that watches and plays no slot.
    virtual Bool hasDedicatedHost() const = 0;
};
