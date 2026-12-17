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

// GeneralsX @bugfix fnc12 09/12/2026 Where a message box fitted to its words (GameClient/MessageBoxFit.h) puts its parts.

#pragma once

#include "GameClient/MessageBoxRectangle.h"

#include <vector>

struct MessageBoxLayout {
    // On the screen.
    MessageBoxRectangle box;
    // In the box: the title keeps its height and EA's distance from the sides.
    int titleWidth = 0;
    MessageBoxRectangle message;
    // The shown buttons, left to right.
    std::vector<MessageBoxRectangle> buttons;
};
