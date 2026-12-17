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

// GeneralsX @bugfix fnc12 11/12/2026 The resolutions the Options menu offers, from the modes the render device lists.
//
// GeneralsX kept only shapes from 4:3 to 16:9 by clamping each mode's width into that range: 1280x1024 became
// 1365x1024, 1366x768 became 1365x768. That is harmless where the game draws into an image of its own that is scaled
// onto a back buffer of the window's size (the SDL builds: "pillarboxed"), but a fullscreen game on Windows switches
// the monitor to the game's resolution, and the monitor has no 1365x1024 mode: the device reset fails and the screen
// stays black. So there a mode outside the range is left out, never changed; a pillarboxed game keeps the clamping.
// Also left out: modes narrower than 800 pixels, of fewer than 24 bits, taller than the display (when its height is
// known), and repeats.
//
// Standalone (no engine types): unit tested in Tests/Catch2/display_mode_filter_tests.cpp.

#pragma once

#include "Common/DisplayMode.h"

#include <vector>

class DisplayModeFilter {
  public:
    std::vector<DisplayMode>
    filter(const std::vector<DisplayMode>& deviceModes, int displayHeight, bool pillarboxed) const;

  private:
    int narrowestWidth(int height) const;

    int widestWidth(int height) const;
};
