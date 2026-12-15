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

// GeneralsX @feature fnc12 14/12/2026 "@state:<window>" in -shellClicks (GameClient/ShellClicks.h): one line
// "SHELL_STATE window=<name> found=yes|no hidden=0|1 enabled=0|1 modal=0|1 x=... y=... width=... height=..." and what
// the gadget shows: a list box's entries, its selected entry and all entries' texts ("a|b|c"), a combo box's text and
// whether its list is open, a radio button's or check box's selection, a static text's or button's text.
// GeneralsX @feature fnc12 15/12/2026 A push button's line also names its enabled image (image=<name>, "-" for none).

#pragma once

#include <string>

struct ShellWindowReport {
    std::string windowName;
};
