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

// END @bugfix fnc12 18/12/2026 Which files of the save directory are scratch pad maps: the maps a loaded save game
// carries, written out there so the game can load them (GameStateMap). An EA map is written as <name>.map, an END map
// file as <name>.endmap; both are deleted on leaving the game, so no .endmap is left behind in Save.
// Standalone (no engine types): Tests/Catch2/scratch_pad_map_files_tests.cpp.

#pragma once

#include <string_view>

class ScratchPadMapFiles {
  public:
    // Whether a file of the save directory, by its name, is a scratch pad map: it ends with .map or .endmap, in any case
    // (EA's save directory was case insensitive).
    bool isScratchPadMap(std::string_view fileName) const;
};
