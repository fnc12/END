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

// GeneralsX @feature fnc12 15/12/2026 "@hover:<window>" in -shellClicks (GameClient/ShellClicks.h): the mouse moves to
// the middle of that window and stays there, as a player's mouse does (the mouse device's own position,
// Mouse::setPosition), so the window manager shows that window's tooltip: the build buttons' popup description, for
// the check of the "Requires:" line (scripts/qa/menus/run-requires-tooltip-checks-macos.sh). Prints "SHELL_HOVER
// window=<name> x=... y=... found=yes|no".

#pragma once

#include <string>

struct ShellMouseHover {
    std::string windowName;
};
