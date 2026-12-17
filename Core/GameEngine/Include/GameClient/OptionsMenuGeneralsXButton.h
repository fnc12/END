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

// GeneralsX @feature fnc12 10/12/2026 The Options menu's GENERALSX OPTIONS button, which opens GeneralsX's own settings
// (GeneralsXMenu.wnd). The owner's decision of 10/12/2026: these settings belong to OPTIONS, not to a button of their
// own in the main menu. EA's bottom row (DEFAULTS, ACCEPT, BACK) fills the window's width, so the button stands in the
// title row, right of OPTIONS and right-aligned with BACK, in the style of BACK (copied from it). It is a child of BACK's
// parent (OptionsMenuParentOld); its place is given in EA's 800x600 units of OptionsMenu.wnd and scaled the way that
// parent was, so it follows any resolution.
// Standalone (no engine types): Tests/Catch2/options_menu_generalsx_button_tests.cpp.

#pragma once

#include <string_view>

#include "GameClient/WindowRectangle.h"

class OptionsMenuGeneralsXButton {
  public:
    // The button's window name; not a Back button for Esc (GameClient/EscapeRouting.h).
    std::string_view windowName() const;

    // The button's place in BACK's parent, from the parent's size (OptionsMenu.wnd:OptionsMenuParentOld) and BACK's
    // place in it (OptionsMenu.wnd:ButtonBack).
    WindowRectangle rectangle(const WindowRectangle& parent, const WindowRectangle& backButton) const;
};
