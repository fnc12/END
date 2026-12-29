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

// The entries of one combo box as ComboBoxNextEntry steps through them: how many there are, which is selected, and
// picking one. Implemented over a GameWindow combo box (ComboBoxEntriesImpl); a mock in the tests.
class ComboBoxEntries {
  public:
    virtual ~ComboBoxEntries() = default;

    // The combo box is shown and enabled: a player can pick from it.
    virtual bool isPickable() const = 0;

    virtual Int length() const = 0;

    // The selected entry; -1 when none is.
    virtual Int selectedIndex() const = 0;

    // Selects the entry as a click on it in the open list does: the list closes, the combo box shows the entry and
    // its owner gets GCM_SELECTED, so the screen checks and takes the choice as it takes any other.
    virtual void pick(Int index) = 0;
};
