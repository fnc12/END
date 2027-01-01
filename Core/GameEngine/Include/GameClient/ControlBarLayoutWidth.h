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

// The width of the rect the control bar is laid out in (ControlBar.wnd and the control bar scheme's art). Both are
// drawn at 800x600; scaled to the screens' layout width on a wide display they were stretched sideways (1920x1080:
// 2.4 times wide, 1.8 times high, the owner's playtest of 30/12/2026). The rect is never wider than 4:3 of the
// display's height, centred, so the bar keeps its shape and the world shows on both sides of it.
class ControlBarLayoutWidth {
  public:
    // screensLayoutWidth: the width the screens are laid out in (Display::getUILayoutWidth(UILayoutArea::screens)),
    // screenHeight the display's height, both in pixels. A display not wider than 4:3, or no display yet (a height of
    // 0 or less), gives screensLayoutWidth.
    Int width(Int screensLayoutWidth, Int screenHeight) const;
};
