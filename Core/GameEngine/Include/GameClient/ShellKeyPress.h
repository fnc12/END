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

// GeneralsX @feature fnc12 14/12/2026 "@key:escape" or "@key:enter" in -shellClicks (GameClient/ShellClicks.h): the key
// pressed and released as the keyboard does (the raw key messages go through the message stream: the focused window
// first, then the fallbacks of WindowTranslator). Prints "SHELL_KEY key=<name>"; headless (no key table) it sends nothing
// and prints "SHELL_KEY key=<name> skipped=headless".

#pragma once

#include <string>

struct ShellKeyPress {
    // The name as written ("escape", "enter").
    std::string keyName;

    // The engine's key code (KeyDefs.h).
    unsigned char key = 0;
};
