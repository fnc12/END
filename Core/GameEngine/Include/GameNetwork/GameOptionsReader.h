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

// GeneralsX @feature fnc12 13/12/2026 A game's options string ("US=1;M=...;S=...;DH=Y;", GameInfoToAsciiString) split
// into its entries for ParseAsciiStringToGameInfo. A key this game does not know is skipped, not an error: a newer
// game or host may add keys (a lightweight dedicated host's flags), and a 0.1.1 client still joins its rooms.
// Standalone (no engine types): Tests/Catch2/game_options_reader_tests.cpp.

#pragma once

#include "GameNetwork/GameOptionsReading.h"

#include <string_view>

class GameOptionsReader
{
public:
	// Splits at ';' (empty items ignored) and each item at its first '=' (the value ends at a newline), as
	// ParseAsciiStringToGameInfo always did. Unknown keys go to skippedKeys, whatever their value; a known key
	// without a value makes the whole string bad (ok FALSE).
	GameOptionsReading read(std::string_view options) const;

	// The keys ParseAsciiStringToGameInfo reads: US, M, MC, MS, SD, C, SR, SC, O, DH and the slot list S.
	bool isKnownKey(std::string_view key) const;
};
