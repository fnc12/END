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

// GeneralsX @feature fnc12 10/12/2026 The Options menu's GENERALSX OPTIONS button (GameClient/OptionsMenuGeneralsXButton.h).

#include "GameClient/OptionsMenuGeneralsXButton.h"

#include <cmath>

namespace {
    // OptionsMenu.wnd in its 800x600 units: the parent OptionsMenuParentOld is (135, 19)-(650, 586); in it BACK is
    // (476, 528)-(635, 560) and the title OPTIONS (152, 21)-(416, 54), over the line at y 55. The button takes the
    // title row's right part, (420, 21)-(635, 53), as tall as BACK.
    constexpr double parentLeft = 135.0;
    constexpr double parentTop = 19.0;
    constexpr double parentWidth = 515.0;
    constexpr double parentHeight = 567.0;
    constexpr double buttonLeft = 420.0;
    constexpr double buttonTop = 21.0;

    int scaled(double units, double scale) {
        return static_cast<int>(std::lround(units * scale));
    }
}

std::string_view OptionsMenuGeneralsXButton::windowName() const {
    return "OptionsMenu.wnd:ButtonGeneralsXOptions";
}

WindowRectangle OptionsMenuGeneralsXButton::rectangle(const WindowRectangle& parent,
                                                      const WindowRectangle& backButton) const {
    const double horizontalScale = parent.width / parentWidth;
    const double verticalScale = parent.height / parentHeight;
    WindowRectangle button;
    button.x = scaled(buttonLeft - parentLeft, horizontalScale);
    button.y = scaled(buttonTop - parentTop, verticalScale);
    // Right-aligned with BACK whatever the rounding.
    button.width = backButton.x + backButton.width - button.x;
    button.height = backButton.height;
    return button;
}
