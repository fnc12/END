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

// The test copy the END Editor's Play button writes into the user data folder's Maps (<Maps>/__EditorTest/
// __EditorTest.endmap) and starts the game on with -testMap. It holds the edited map, with that map's own name, so it is
// not one of the player's maps: the editor leaves it out of its map list and the game out of its map dialogs.

#include <string_view>

namespace end_map {

    struct EditorTestMap {
        // The name of the test copy's folder and file.
        static constexpr std::string_view name = "__EditorTest";
    };
}
