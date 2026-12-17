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

// GeneralsX @bugfix fnc12 09/12/2026 What a message box fitted to its words (GameClient/MessageBoxFit.h) starts from: EA's
// MessageBox.wnd as the game made it for this screen, and the measured widths of the words. Pixels.

#pragma once

#include <vector>

struct MessageBoxFitInput {
    int screenWidth = 0;
    int screenHeight = 0;
    // EA's box and its parts.
    int boxWidth = 0;
    int titleLeft = 0;
    // The bar the title sits in, with the line under it.
    int titleBarHeight = 0;
    // The message's distance from the box's sides; also the space above and under it.
    int margin = 0;
    // Under the buttons.
    int bottomMargin = 0;
    int buttonWidth = 0;
    int buttonHeight = 0;
    // The words, each on one line.
    int titleTextWidth = 0;
    // The widest part of the message that cannot wrap: its longest word (the browser link).
    int messageTextWidth = 0;
    // The shown buttons, left to right (top to bottom when stacked).
    std::vector<int> buttonTextWidths;
    // GeneralsX @feature fnc12 12/12/2026 One button under another, all as wide as the widest (the sign-in's providers:
    // SIGN IN WITH TELEGRAM, APPLE, GOOGLE and CANCEL do not fit in one row).
    bool stackButtons = false;
};
