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

#include "Common/LanTestSlotSettingParser.h"

#include <cstdlib>
#include <string>

LanTestSlotSetting LanTestSlotSettingParser::parseItem(std::string_view item) const {
    LanTestSlotSetting setting;
    const std::vector<std::string_view> fields = split(item, ':');
    if (!fields.empty() && !fields.at(0).empty()) {
        setting.faction = std::string(fields.at(0));
    }
    if (fields.size() > 1 && !fields.at(1).empty()) {
        setting.startPosition = std::atoi(std::string(fields.at(1)).c_str()) - 1;
    }
    if (fields.size() > 2 && !fields.at(2).empty()) {
        setting.team = std::atoi(std::string(fields.at(2)).c_str()) - 1;
    }
    return setting;
}

std::vector<LanTestSlotSetting> LanTestSlotSettingParser::parseList(std::string_view list) const {
    std::vector<LanTestSlotSetting> settings;
    for (const std::string_view item: split(list, ';')) {
        settings.push_back(parseItem(item));
    }
    return settings;
}

std::vector<BotRoomSeat>
LanTestSlotSettingParser::seats(int humans, std::string_view computerPlayers, std::string_view slots) const {
    const std::vector<LanTestSlotSetting> settings = parseList(slots);
    std::vector<BotRoomSeat> roomSeats;
    const auto addSeat = [&settings, &roomSeats](std::size_t slotIndex, BotRoomSeat seat) {
        if (slotIndex < settings.size()) {
            if (settings.at(slotIndex).isObserver()) {
                return;
            }
            seat.team = settings.at(slotIndex).team.value_or(-1);
        }
        roomSeats.push_back(seat);
    };
    for (int human = 0; human < humans; ++human) {
        addSeat(static_cast<std::size_t>(human), BotRoomSeat());
    }
    std::size_t slotIndex = humans > 0 ? static_cast<std::size_t>(humans) : 0;
    for (const std::string_view difficulty: split(computerPlayers, ';')) {
        BotRoomSeat seat;
        seat.kind = BotRoomSeat::Kind::computer;
        seat.difficulty = std::string(difficulty);
        addSeat(slotIndex++, seat);
    }
    return roomSeats;
}

std::vector<std::string_view> LanTestSlotSettingParser::split(std::string_view list, char separator) const {
    std::vector<std::string_view> items;
    while (!list.empty()) {
        const std::size_t position = list.find(separator);
        items.push_back(list.substr(0, position));
        list.remove_prefix(position == std::string_view::npos ? list.size() : position + 1);
    }
    return items;
}
