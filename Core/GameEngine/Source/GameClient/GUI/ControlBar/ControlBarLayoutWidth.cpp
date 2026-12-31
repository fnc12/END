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

#include "GameClient/ControlBarLayoutWidth.h"

#include <cmath>

namespace {
    // The shape of the control bar's art: ControlBar.wnd and ControlBarScheme.ini are made at 800x600.
    constexpr Int layoutCreationWidth = 800;
    constexpr Int layoutCreationHeight = 600;
}

Int ControlBarLayoutWidth::width(Int screensLayoutWidth, Int screenHeight) const {
    if (screenHeight <= 0) {
        return screensLayoutWidth;
    }
    const Int widestWidth =
        static_cast<Int>(std::lround(static_cast<double>(screenHeight) * layoutCreationWidth / layoutCreationHeight));
    if (screensLayoutWidth > widestWidth) {
        return widestWidth;
    }
    return screensLayoutWidth;
}
