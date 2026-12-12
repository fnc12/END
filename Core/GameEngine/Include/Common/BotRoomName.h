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

// GeneralsX @feature fnc12 12/12/2026 The lobby name of an END bot host (-lanTest host with -lanTestSignIn): the LAN
// lobby lists a game under its host's player name, so the bot plays as "[BOT] <map> <difficulty>", e.g.
// "[BOT] Hormuz hard", and people see at once that a computer hosts it. The name must fit the lobby's player
// name (g_lanPlayerNameLength characters): when the map's name does not fit whole, its last words that fit are
// kept, without a joining word in front ("Straight to Hormuz" becomes "Hormuz"), and a single word too long is
// cut. The map list's player count after a map's name ("Straight to Hormuz (4)") is dropped. Standalone (no
// engine types): Tests/Catch2/bot_room_name_tests.cpp.

#pragma once

#include <cstddef>
#include <string>
#include <string_view>

class BotRoomName
{
public:
	// UTF-8 in and out: `mapName` the map's display name, `computerPlayers` the -lanTestAI list ("hard",
	// "easy;hard"), at most `maximumCharacters` characters (code points).
	std::string make(std::string_view mapName, std::string_view computerPlayers, std::size_t maximumCharacters) const;

	// "(4)": the player count the map list puts after a map's name.
	bool isPlayerCount(std::string_view word) const;

	// The number of characters (code points) of UTF-8 text.
	std::size_t characterCount(std::string_view text) const;

	// The first `characters` characters of UTF-8 text.
	std::string_view firstCharacters(std::string_view text, std::size_t characters) const;
};
