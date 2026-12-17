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

// GeneralsX @feature fnc12 08/12/2026 Reads a Valve KeyValues text file (Steam's libraryfolders.vdf, an
// appmanifest_<app>.acf): "key" "text" pairs and "key" { ... } blocks, // comments, the escapes \\ \" \n \t in
// quoted strings. The whole file is one block (its top entries). Malformed text (an unclosed block or string) gives
// nullopt. GameDataLocator finds the player's Steam libraries and Zero Hour's folder with it.
// Standalone (no engine types): Tests/Catch2/game_data_locator_tests.cpp.

#pragma once

#include <optional>
#include <string_view>

#include "Common/ValveDataNode.h"

class ValveDataReader {
  public:
    std::optional<ValveDataNode> read(std::string_view text) const;
};
