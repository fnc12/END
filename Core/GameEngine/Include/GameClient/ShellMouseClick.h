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

// GeneralsX @feature fnc12 14/12/2026 "@click:<window>" in -shellClicks (GameClient/ShellClicks.h): a left click at the
// middle of that window, as the mouse makes it (the raw mouse messages go through the message stream, so the window
// manager decides who gets it: a modal dialog keeps the windows behind it from the click, unlike a button press that
// goes straight to the button). Prints "SHELL_CLICK mouse window=<name> x=... y=... found=yes|no".

#pragma once

#include <string>

struct ShellMouseClick {
    std::string windowName;
};
