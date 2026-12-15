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

// GeneralsX @feature fnc12 15/12/2026 "@mouse:back" or "@mouse:forward" in -shellClicks (GameClient/ShellClicks.h): that
// side mouse button pressed and released through the mouse device's own events (Mouse::simulateSideButtonClick: SDL's
// SDL_BUTTON_X1 and X2, Win32's WM_XBUTTONDOWN), so the device's translation, the mouse and
// GameClient/ShellMouseSideButtons.h all run as for a player's mouse. Prints "SHELL_MOUSE button=<name> sent=yes|no".

#pragma once

#include <string>

#include "GameClient/MouseSideButton.h"

struct ShellMouseSideButtonPress {
    // The name as written ("back", "forward").
    std::string buttonName;

    MouseSideButton mouseSideButton = MouseSideButton::None;
};
