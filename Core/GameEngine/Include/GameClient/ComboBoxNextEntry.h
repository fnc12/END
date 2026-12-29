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

#include "Lib/BaseType.h"

#include <functional>
#include <optional>

class ComboBoxEntries;

// A right click on a combo box of the game setup screens (skirmish, LAN, online: GameNetwork/LobbySlotComboBoxes.h):
// the entry after the selected one is picked, as if the player had opened the list and clicked it, without opening
// it. After the last entry comes the first again. A combo box that is hidden or disabled stays as it is.
class ComboBoxNextEntry {
  public:
    // Picks the entry after the selected one (the first when none is selected), skipping the entries isCandidate
    // (given the entry's index) refuses. False when nothing was picked: the combo box cannot be picked from, or it
    // has no other entry isCandidate accepts.
    bool selectNext(ComboBoxEntries& comboBoxEntries, const std::function<bool(Int)>& isCandidate) const;

    // The index selectNext picks out of length entries with selectedIndex selected (-1 for none); none when it picks
    // nothing. The selected entry itself is never next.
    std::optional<Int> findNextIndex(Int selectedIndex, Int length, const std::function<bool(Int)>& isCandidate) const;
};
