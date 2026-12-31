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

#pragma once

#include "Lib/BaseType.h"

// The parts of the display the game's .wnd layouts are laid out in (Display::getUILayoutWidth). The layouts are made
// at 800x600 (4:3) and scaled into their area.
enum class UILayoutArea : UnsignedByte {
    screens,  // menus, popups and the in-game windows: the whole display, a centred 16:9 rect with UltrawideUI
    controlBar,  // the control bar at the bottom of a game: never wider than 4:3, its art's own shape
};
