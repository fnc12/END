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

// GeneralsX @bugfix fnc12 10/12/2026 The resolution of a game that has none in Options.ini (a fresh install) or on its
// command line. GameData.ini says 800x600, a 4:3 mode: fullscreen on a wide monitor it showed with black bars at the
// sides (the owner's 2560x1440), however fast the machine. Now such a game takes the desktop's own resolution, the
// one the monitor is made for; when the device does not list it, the largest listed mode of the desktop's shape that
// fits the desktop, else the largest listed one that fits; with no desktop size known, the old default. The choice
// is not written to Options.ini: the player's choice in OPTIONS is.
//
// GeneralsX @bugfix fnc12 11/12/2026 The same holds for an Options.ini resolution the device does not list (an old
// Options.ini, or one shared with the retail game in Documents, from another monitor): the game no longer starts in
// a mode the display does not have. chooseAtStart() keeps -xres/-yres always and Options.ini's resolution only when
// the device lists it.
//
// Standalone (no engine types): unit tested in Tests/Catch2/default_resolution_choice_tests.cpp.

#pragma once

#include "Common/DisplayResolution.h"
#include "Common/ResolutionSource.h"

#include <vector>

class DefaultResolutionChoice {
  public:
    DisplayResolution choose(const DisplayResolution& desktopResolution,
                             const std::vector<DisplayResolution>& supportedResolutions,
                             const DisplayResolution& fallbackResolution) const;

    // The resolution a fullscreen game starts at: gameResolution (GlobalData's, from resolutionSource) when the player
    // chose it and the device lists it (or lists nothing), else choose() with gameResolution as the fallback.
    DisplayResolution chooseAtStart(ResolutionSource resolutionSource,
                                    const DisplayResolution& gameResolution,
                                    const DisplayResolution& desktopResolution,
                                    const std::vector<DisplayResolution>& supportedResolutions) const;

  private:
    bool fits(const DisplayResolution& displayResolution, const DisplayResolution& desktopResolution) const;

    bool sameShape(const DisplayResolution& displayResolution, const DisplayResolution& desktopResolution) const;

    long long area(const DisplayResolution& displayResolution) const;
};
