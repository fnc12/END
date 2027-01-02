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

// The Options menu's "Camera Height" slider stands next to EA's "Scroll Speed" (OptionsMenu.wnd:ScrollParent, whose
// rows are full: checkboxes above, the network options below). EA's scroll speed label and slider keep the left part
// of their rows, the camera height label and slider take the right part, with a gap between them.
// Standalone (no engine types): Tests/Catch2/options_menu_camera_height_layout_tests.cpp.

#pragma once

#include <string_view>

#include "GameClient/WindowRectangle.h"

class OptionsMenuCameraHeightLayout {
  public:
    // The windows' names: EA's label and slider of the scroll speed, and the camera height's copies of them.
    std::string_view scrollSpeedLabelName() const;
    std::string_view scrollSpeedSliderName() const;
    std::string_view cameraHeightLabelName() const;
    std::string_view cameraHeightSliderName() const;

    // The row's part left of the gap: for EA's scroll speed.
    WindowRectangle leftPart(const WindowRectangle& row) const;

    // The row's part right of the gap, as wide as the left part and right-aligned with the row: for the camera height.
    WindowRectangle rightPart(const WindowRectangle& row) const;
};
