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

#include "GameNetwork/GameOptionsReader.h"

#include <array>

GameOptionsReading GameOptionsReader::read(std::string_view options) const {
    GameOptionsReading reading;
    std::size_t position = 0;
    while (position < options.size()) {
        std::size_t end = options.find(';', position);
        if (end == std::string_view::npos) {
            end = options.size();
        }
        std::string_view item = options.substr(position, end - position);
        position = end + 1;
        // strtok: leading separators are skipped, an empty item is no item.
        const std::size_t keyStart = item.find_first_not_of('=');
        if (keyStart == std::string_view::npos) {
            continue;
        }
        item.remove_prefix(keyStart);
        const std::size_t equals = item.find('=');
        const std::string_view key = item.substr(0, equals);
        std::string_view value;
        if (equals != std::string_view::npos) {
            value = item.substr(equals + 1);
            const std::size_t valueStart = value.find_first_not_of('\n');
            value = valueStart == std::string_view::npos ? std::string_view() : value.substr(valueStart);
            value = value.substr(0, value.find('\n'));
        }
        if (!isKnownKey(key)) {
            reading.skippedKeys.emplace_back(key);
            continue;
        }
        if (value.empty()) {
            reading.ok = false;
            return reading;
        }
        reading.entries.push_back(GameOptionsEntry{std::string(key), std::string(value)});
    }
    return reading;
}

bool GameOptionsReader::isKnownKey(std::string_view key) const {
    // END @feature fnc12 17/12/2026 EV: the host's END build (GameNetwork/EndLobbyBuild.h).
    static constexpr std::array<std::string_view, 12> knownKeys =
        {"US", "M", "MC", "MS", "SD", "C", "SR", "SC", "O", "DH", "EV", "S"};
    for (const std::string_view knownKey: knownKeys) {
        if (key == knownKey) {
            return true;
        }
    }
    return false;
}
