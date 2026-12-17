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

// GeneralsX @feature fnc12 14/12/2026 The map dialog's places for a screen size (the owner's design of 14/12/2026): a
// panel over nearly the whole screen with margins, the title and a row of tabs at its top (room for any number of tabs and
// a search field), the map list below on the left, the preview square and the Accept and Cancel buttons on the right.
// Heights follow the screen's height like EA's 800 x 600 layouts. Standalone (no engine types):
// Tests/Catch2/map_select_dialog_layout_tests.cpp.

#pragma once

#include "GameClient/MapSelectDialogPlaces.h"

class MapSelectDialogLayout {
  public:
    MapSelectDialogPlaces placesFor(int screenWidth, int screenHeight) const;

  private:
    // A length of EA's 800 x 600 layouts on a screen this high.
    int scaled(int length, int screenHeight) const;
};
