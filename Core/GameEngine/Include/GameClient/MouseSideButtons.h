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

// What a press of a side mouse button (GameClient/MouseSideButton.h) does, as in a web browser. Back in a shell menu is
// Esc, pressed and released as the keyboard does (the raw key messages go through the message stream: the focused
// window, the screen's own Esc handler, then the fallbacks of WindowTranslator, among them GameClient/ShellEscape.h),
// so it does exactly what that screen's Back or Cancel does. In a match (a game that is not the shell's background
// map) Back closes the window over the game Esc closes first (GameClient/InGameOverlays.h: the General's Powers window,
// the Tab player list), as that window's own close button does; with none open, or with the pause menu open, it does
// nothing: Esc there would open or close the pause menu, Back never does. Forward does nothing anywhere: the shell
// keeps no history of the screens gone back from, and Esc's targets (a closed dialog, a cancelled edit, a collapsed
// submenu) have no single way to be opened again. Called by Mouse::createStreamMessages; client only, it never
// reaches the game logic, the network or the recorder.

#pragma once

#include "GameClient/MouseSideButton.h"

class MouseSideButtons {
  public:
    // true when the press did something (Esc in the shell, a window over a match closed).
    bool press(MouseSideButton mouseSideButton) const;

  private:
    // Back in a shell menu: Esc pressed and released.
    bool pressShellEscape() const;

    // Back in a match: the window over the game Esc closes first is closed.
    bool closeInGameOverlay() const;
};
