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

// GeneralsX @feature fnc12 15/12/2026 The main menu's line about a newer END (Common/UpdateCheck.h): "END 0.1.5 is
// available - download" (EndMenuText::updateAvailable, in Russian with the game's Russian text) just above the version
// in the corner, in the version's font, light blue, white under the mouse. A click opens the download page in the
// browser (Platform::OpenBrowserURL); nothing is installed. The line is a push button without a frame, named
// "MainMenu.wnd:EndUpdateNotice" (the checks find it by that name).

#pragma once

#include "Lib/BaseType.h"

class GameWindow;

class UpdateNoticeLine {
  public:
    // The main menu keys the line's name on every start, whether a line is shown or not: name keys are handed out in
    // the order of first use, and a key made only on machines that see a newer version would shift later ones there.
    void keyName() const;

    // Every frame of the main menu: once the check found a newer release, the line appears over versionLabel (both in
    // parent).
    void update(GameWindow& parent, GameWindow& versionLabel);

    // The click is on the line.
    Bool owns(const GameWindow* control) const;

    void openDownloadPage() const;

    // The main menu's shutdown.
    void destroy();

  private:
    GameWindow* line = nullptr;
};
