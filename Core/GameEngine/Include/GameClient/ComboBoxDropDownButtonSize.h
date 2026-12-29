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

// The width of a combo box's drop down button (the arrow at its right end, GameWindowManager::gogoGadgetComboBox).
// EA made it 21 pixels at any resolution while the combo box itself, laid out at 800x600 in its .wnd, grows with
// the screen: at 1920x1080 the arrow was 21 pixels wide and 43 high, its image squeezed to a thin column. It grows
// with the layout now, by the smaller of the layout's two scales, so it keeps the shape it has at 800x600 and the
// text beside it never gets less of the box than it has there.
class ComboBoxDropDownButtonSize {
  public:
    // layoutWidth: the width the screens are laid out in (Display::getUILayoutWidth), screenHeight the display's
    // height, both in pixels; 0 or less (no display yet) leaves EA's 21.
    Int width(Int layoutWidth, Int screenHeight) const;
};
