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

#include "GameClient/ComboBoxEntries.h"

class GameWindow;

// ComboBoxEntries of a combo box window (GameClient/GadgetComboBox.h).
class ComboBoxEntriesImpl final : public ComboBoxEntries {
  public:
    explicit ComboBoxEntriesImpl(GameWindow& comboBox);

    bool isPickable() const override;

    Int length() const override;

    Int selectedIndex() const override;

    void pick(Int index) override;

  private:
    GameWindow& comboBox;
};
