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

// GeneralsX @feature fnc12 09/12/2026 A push button of the shell screen on top, as Esc sees it (GameClient/EscapeRouting.h).
// GeneralsX @bugfix fnc12 10/12/2026 Also a button of a message box, as Esc and Enter see it.

#pragma once

#include <string>

struct ShellButton {
    std::string name;  // the window's name from its .wnd file, e.g. "MainMenu.wnd:ButtonMultiBack"
    bool visible = false;  // the button and all its parents are shown
    bool enabled = false;
};
