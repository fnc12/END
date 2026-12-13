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

// GeneralsX @feature fnc12 13/12/2026 What GameOptionsReader::read makes of a game's options string.
// Standalone (no engine types): Tests/Catch2/game_options_reader_tests.cpp.

#pragma once

#include "GameNetwork/GameOptionsEntry.h"

#include <string>
#include <vector>

struct GameOptionsReading
{
	bool ok = true;                        // FALSE: a known key had no value, the options are bad
	std::vector<GameOptionsEntry> entries;  // the known entries in their order
	std::vector<std::string> skippedKeys;   // keys this game does not know (from a newer game), skipped
};
