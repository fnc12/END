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

#include "GameNetwork/LobbySlots.h"

class GameInfo;

// The slots of a lobby's GameInfo (skirmish or LAN).
class LobbySlotsImpl final : public LobbySlots {
  public:
    explicit LobbySlotsImpl(GameInfo& gameInfo);

    SlotState getState(Int slotIndex) const override;

    void setState(Int slotIndex, SlotState slotState) override;

    Int getPlayerTemplate(Int slotIndex) const override;

    void setPlayerTemplate(Int slotIndex, Int playerTemplate) override;

    Int getTeamNumber(Int slotIndex) const override;

    void setTeamNumber(Int slotIndex, Int teamNumber) override;

    Int getStartPosition(Int slotIndex) const override;

    void setStartPosition(Int slotIndex, Int startPosition) override;

    Bool hasDedicatedHost() const override;

  private:
    GameInfo& gameInfo;
};
