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

#include "GameClient/ComboBoxEntriesImpl.h"

#include "GameClient/GadgetComboBox.h"
#include "GameClient/GameWindow.h"

ComboBoxEntriesImpl::ComboBoxEntriesImpl(GameWindow& comboBox) : comboBox(comboBox) {}

bool ComboBoxEntriesImpl::isPickable() const {
    return !this->comboBox.winIsHidden() && this->comboBox.winGetEnabled();
}

Int ComboBoxEntriesImpl::length() const {
    return GadgetComboBoxGetLength(&this->comboBox);
}

Int ComboBoxEntriesImpl::selectedIndex() const {
    Int selectedIndex = -1;
    GadgetComboBoxGetSelectedPos(&this->comboBox, &selectedIndex);
    return selectedIndex;
}

void ComboBoxEntriesImpl::pick(Int index) {
    // As a click in the open list: the list box's selection tells the combo box (GLM_SELECTED), which closes the list,
    // shows the entry and tells its owner (GCM_SELECTED).
    GadgetComboBoxSetSelectedPos(&this->comboBox, index);
}
