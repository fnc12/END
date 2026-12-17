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

// GeneralsX @feature fnc12 13/12/2026 -lanTestSlots read into LanTestSlotSetting items, and the seats of the room a
// host makes with them (the bot room's title, Common/BotRoomName.h). Standalone (no engine types):
// Tests/Catch2/lan_test_slot_setting_tests.cpp.

#pragma once

#include "Common/BotRoomSeat.h"
#include "Common/LanTestSlotSetting.h"

#include <string_view>
#include <vector>

class LanTestSlotSettingParser {
  public:
    // "faction:start:team" (start and team 1-based, 0 random / none).
    LanTestSlotSetting parseItem(std::string_view item) const;

    // "item;item;...": one setting per slot in slot order; an empty item sets nothing.
    std::vector<LanTestSlotSetting> parseList(std::string_view list) const;

    // The seats of a hosted room: `humans` human slots (the host first), then one computer per item of
    // `computerPlayers` ("easy;hard"), with the teams of `slots`; observers are no seats.
    std::vector<BotRoomSeat> seats(int humans, std::string_view computerPlayers, std::string_view slots) const;

    // "a;b;;c" split at `separator`, empty items kept.
    std::vector<std::string_view> split(std::string_view list, char separator) const;
};
