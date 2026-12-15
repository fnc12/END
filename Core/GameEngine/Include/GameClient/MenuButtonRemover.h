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

// GeneralsX @feature fnc12 15/12/2026 Takes a button out of a menu column of a layout the game data owns: the Steam
// release's MainMenu.wnd (PatchWindow.big) adds CUSTOM MISSION to the Single Player column, which lists missions END
// does not have (the owner's decision of 15/12/2026: no such button). The button is destroyed, the buttons below it in
// its column move up by its step (the distance to the next button), and the frames around it (the column and its
// parents up to the layout's root, those that reach below the button) get shorter by the same step: the column looks as
// it does without the Steam patch, and the menu's transitions, which find their windows by name when they start, skip
// the missing button.

#pragma once

#include "Lib/BaseType.h"

#include <string_view>

class GameWindow;

class MenuButtonRemover {
  public:
    // The button's name is keyed every time (name keys go in the order of first use: the same on every machine,
    // whether its data has the button or not). TRUE: the button was there and is gone.
    Bool remove(GameWindow& root, std::string_view buttonName) const;
};
