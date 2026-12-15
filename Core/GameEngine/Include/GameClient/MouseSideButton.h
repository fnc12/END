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

// GeneralsX @feature fnc12 15/12/2026 The side buttons of a mouse: X1 (Back, the one nearer to the player) and X2
// (Forward), as SDL (SDL_BUTTON_X1, SDL_BUTTON_X2) and Win32 (WM_XBUTTONDOWN with XBUTTON1, XBUTTON2) name them. A mouse
// device sets it in MouseIO for the press of one; what it does: GameClient/ShellMouseSideButtons.h.

#pragma once

enum class MouseSideButton {
    None,
    Back,
    Forward,
};
