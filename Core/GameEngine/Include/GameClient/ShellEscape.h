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

// GeneralsX @feature fnc12 09/12/2026 Esc in the shell presses the Back (or Cancel) button of the screen on top, when
// the screen does not handle Esc itself (EA wrote that by hand per screen; the main menu and its submenus have none,
// and the Options menu's handler never gets the key: its parent window takes no keyboard focus).
// Which button: EscapeRouting::shellBackButton (GameClient/EscapeRouting.h); this class finds the buttons and presses
// the chosen one the way a mouse click does. Called by WindowTranslator for an Esc no window used.

#pragma once

#include <vector>

#include "GameClient/ShellButton.h"

class GameWindow;

class ShellEscape
{
public:
	// Presses the Back or Cancel button of the topmost layout that has one shown, from the top down to the shell
	// screen on top. FALSE when there is none to press, the shell is not active or a modal window (a message box) is up.
	Bool pressBackButton() const;

private:
	// The push buttons of window and its children, depth first.
	void collectButtons(GameWindow *window, std::vector<GameWindow *> &buttons, std::vector<ShellButton> &shellButtons) const;
	// The window and all its parents are shown.
	Bool isShown(GameWindow *window) const;
};
