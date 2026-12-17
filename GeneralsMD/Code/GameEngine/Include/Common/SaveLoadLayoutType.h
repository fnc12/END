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

#pragma once

#include "Lib/BaseType.h"

// END @refactor fnc12 17/12/2026 Was a plain enum with SLLT_ prefixes in GameState.h; now an enum class in its own
// file. The values are the same as before (0, 1, 2, 3).
// The save/load window is used for a variety of formats, using this type during the
// save/load menu initialization you can make that menu allow loading only, or allow
// both saving and loading from the same menu.
enum class SaveLoadLayoutType : Int {
    invalid = 0,
    saveAndLoad = 1,
    loadOnly = 2,
    saveOnly = 3,
};
