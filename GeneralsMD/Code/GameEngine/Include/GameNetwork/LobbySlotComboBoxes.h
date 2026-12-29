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

#include "GameNetwork/NetworkDefs.h"

#include <span>

class GameInfo;
class GameWindow;

// The per-slot combo boxes of a game setup screen (skirmish, LAN, online: the arrays GameNetwork/GUIUtil.h's
// UpdateSlotList fills), for the right click that picks a list's next entry without opening it (the owner's wish of
// 28/12/2026: a computer's difficulty Easy, Medium, Hard; the next faction, team and color). The pick goes through the
// screen's GCM_SELECTED as a left click in the list does (GameClient/ComboBoxNextEntry.h), so the screen checks and
// sends it as any other choice. A box that is missing (nullptr) is skipped.
class LobbySlotComboBoxes {
  public:
    // One box per slot: the screen's arrays, which live as long as the game.
    using SlotWindows = std::span<GameWindow* const, MAX_SLOTS>;

    LobbySlotComboBoxes(SlotWindows playerComboBoxes,
                        SlotWindows colorComboBoxes,
                        SlotWindows playerTemplateComboBoxes,
                        SlotWindows teamComboBoxes);

    // Marks the boxes to take right clicks (WIN_STATUS_RIGHT_CLICK): a right click on one sends GBM_SELECTED_RIGHT
    // to the screen.
    void takeRightClicks() const;

    // A right click on control: when it is one of the boxes, picks its next entry. A player list steps through the
    // states LobbySlotStateCycle offers the slot (its entries are the states in SlotState order, Open to Hard, then a
    // human's name); the other lists through all their entries (a color another slot has is not in the list). False
    // when control is none of the boxes or nothing was picked.
    bool selectNextEntry(const GameWindow& control, const GameInfo& gameInfo) const;

  private:
    // The slot whose box of these control is; -1 for none.
    Int findSlot(SlotWindows comboBoxes, const GameWindow& control) const;

    bool selectNextPlayerState(GameWindow& playerComboBox, Int slotIndex, const GameInfo& gameInfo) const;

    SlotWindows playerComboBoxes;
    SlotWindows colorComboBoxes;
    SlotWindows playerTemplateComboBoxes;
    SlotWindows teamComboBoxes;
};
