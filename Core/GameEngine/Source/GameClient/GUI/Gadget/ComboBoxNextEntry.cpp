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

#include "GameClient/ComboBoxNextEntry.h"

#include "GameClient/ComboBoxEntries.h"

bool ComboBoxNextEntry::selectNext(ComboBoxEntries& comboBoxEntries,
                                   const std::function<bool(Int)>& isCandidate) const {
    if (!comboBoxEntries.isPickable()) {
        return false;
    }
    const Int length = comboBoxEntries.length();
    const std::optional<Int> nextIndex = this->findNextIndex(comboBoxEntries.selectedIndex(), length, isCandidate);
    if (!nextIndex.has_value()) {
        return false;
    }
    comboBoxEntries.pick(*nextIndex);
    return true;
}

std::optional<Int>
ComboBoxNextEntry::findNextIndex(Int selectedIndex, Int length, const std::function<bool(Int)>& isCandidate) const {
    // A selection outside the list counts as none: the first entry the screen takes comes next.
    const Int startIndex = selectedIndex >= 0 && selectedIndex < length ? selectedIndex : -1;
    for (Int step = 1; step <= length; ++step) {
        const Int index = (startIndex + step) % length;
        if (index == startIndex) {
            break;
        }
        if (isCandidate(index)) {
            return index;
        }
    }
    return std::nullopt;
}
