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

// GeneralsX @feature fnc12 12/12/2026 The lobby name of an END bot host (-lanTest host with -lanTestSignIn).
// GeneralsX @feature fnc12 13/12/2026 Rooms by what they are, not by who hosts them: the owner's players asked "why is
// there an observer?" of the visible "[BOT] Hormuz hard" observer slot. A bot host is now a dedicated host
// (GameInfo::hasDedicatedHost) that nobody sees among the players, and the lobby lists its room by a title made of the
// room's seats, "[BOT] vs Hard AI · 1v1 · Straight to Hormuz" (any length: the lobby builds it from the game options it
// receives, LANGameInfo::getListedName). The host's own player name, which the LAN protocol keeps to
// g_lanPlayerNameLength (20) characters and which still shows where a name must (a chat line, the disconnect window),
// is the short "[BOT] 1v1 Hard AI". Standalone (no engine types): Tests/Catch2/bot_room_name_tests.cpp.

#pragma once

#include "Common/BotRoomSeat.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

class BotRoomName {
  public:
    // "[BOT] vs Hard AI · 1v1 · Straight to Hormuz" (UTF-8): the opponents, the mode, the map (its display name; the
    // map list's player count after it is dropped). Without computers: "[BOT] 1v1 · <map>"; without a map name the
    // last part is left out.
    std::string title(const std::vector<BotRoomSeat>& seats, std::string_view mapName) const;

    // "[BOT] 1v1 Hard AI", at most `maximumCharacters` characters (code points).
    std::string hostName(const std::vector<BotRoomSeat>& seats, std::size_t maximumCharacters) const;

    // "1v1", "2v2", "FFA" (more than two seats, each on its own), "2v1" (teams of different sizes); seats without a
    // team are teams of one, but an open slot is counted in the smallest team when there are teams (the host puts
    // the person who takes it on a team: the 2v2 room before anybody joined is "2v2", not "2v1v1").
    std::string mode(const std::vector<BotRoomSeat>& seats) const;

    // "Hard AI", "Easy/Hard AI" (the computers' difficulties, easiest first); empty without computers.
    std::string computers(const std::vector<BotRoomSeat>& seats) const;

    // The map's display name without the map list's player count ("Straight to Hormuz (4)": "Straight to Hormuz").
    std::string_view mapTitle(std::string_view mapName) const;

    // "(4)": the player count the map list puts after a map's name.
    bool isPlayerCount(std::string_view word) const;

    // The number of characters (code points) of UTF-8 text.
    std::size_t characterCount(std::string_view text) const;

    // The first `characters` characters of UTF-8 text.
    std::string_view firstCharacters(std::string_view text, std::size_t characters) const;
};
