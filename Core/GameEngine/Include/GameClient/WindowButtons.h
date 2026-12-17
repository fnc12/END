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

// GeneralsX @bugfix fnc12 10/12/2026 The push buttons of a window as Esc and Enter see them, and pressing one the way
// a mouse click does. Shared by ShellEscape (the shell screen's Back button) and MessageBoxKeys (a message box's OK,
// NO or CANCEL); which button to press is EscapeRouting's choice (GameClient/EscapeRouting.h).

#pragma once

#include <vector>

#include "GameClient/ShellButton.h"

class GameWindow;

class WindowButtons {
  public:
    // The push buttons of window and its children, depth first: the windows, and what EscapeRouting sees of them.
    void collect(GameWindow* window, std::vector<GameWindow*>& buttons, std::vector<ShellButton>& shellButtons) const;

    // What GadgetPushButtonInput sends for a click.
    void press(GameWindow* button) const;

  private:
    // The window and all its parents are shown.
    Bool isShown(GameWindow* window) const;
};
