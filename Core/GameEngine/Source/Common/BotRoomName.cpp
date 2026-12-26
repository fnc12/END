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

#include "Common/BotRoomName.h"

#include <algorithm>
#include <array>
#include <map>

namespace {
    constexpr std::string_view botMark = "[BOT]";
    // U+00B7 MIDDLE DOT between the title's parts (every font of the game has it: Latin-1).
    constexpr std::string_view partSeparator = " \xC2\xB7 ";
    constexpr std::array<std::string_view, 3> difficultyOrder = {"easy", "medium", "hard"};
}

std::string BotRoomName::title(const std::vector<BotRoomSeat>& seats, std::string_view mapName) const {
    std::string text(botMark);
    text.push_back(' ');
    const std::string computerText = computers(seats);
    if (!computerText.empty()) {
        text.append("vs ");
        text.append(computerText);
        text.append(partSeparator);
    }
    text.append(mode(seats));
    const std::string_view map = mapTitle(mapName);
    if (!map.empty()) {
        text.append(partSeparator);
        text.append(map);
    }
    return text;
}

std::string BotRoomName::hostName(const std::vector<BotRoomSeat>& seats, std::size_t maximumCharacters) const {
    std::string text(botMark);
    text.push_back(' ');
    text.append(mode(seats));
    const std::string computerText = computers(seats);
    if (!computerText.empty()) {
        text.push_back(' ');
        text.append(computerText);
    }
    return std::string(firstCharacters(text, maximumCharacters));
}

std::string BotRoomName::mode(const std::vector<BotRoomSeat>& seats) const {
    // The size of every team; a seat without a team is a team of its own.
    std::map<int, int> teamSizes;
    std::vector<int> sizes;
    int openSlots = 0;
    for (const BotRoomSeat& seat: seats) {
        if (seat.kind == BotRoomSeat::Kind::openSlot && seat.team < 0) {
            ++openSlots;
        } else if (seat.team < 0) {
            sizes.push_back(1);
        } else {
            ++teamSizes[seat.team];
        }
    }
    for (const auto& [team, size]: teamSizes) {
        sizes.push_back(size);
    }
    for (; openSlots > 0; --openSlots) {
        if (teamSizes.empty()) {
            sizes.push_back(1);
            continue;
        }
        // The smallest team (the first of equal ones) gets the seat.
        auto smallest = std::min_element(sizes.end() - static_cast<std::ptrdiff_t>(teamSizes.size()), sizes.end());
        ++*smallest;
    }
    if (sizes.size() > 2 && std::all_of(sizes.begin(), sizes.end(), [](int size) {
            return size == 1;
        })) {
        return "FFA";
    }
    std::sort(sizes.begin(), sizes.end(), [](int left, int right) {
        return left > right;
    });
    std::string text;
    for (const int size: sizes) {
        if (!text.empty()) {
            text.push_back('v');
        }
        text.append(std::to_string(size));
    }
    return text;
}

std::string BotRoomName::computers(const std::vector<BotRoomSeat>& seats) const {
    std::vector<std::string> difficulties;
    for (const BotRoomSeat& seat: seats) {
        if (seat.kind == BotRoomSeat::Kind::computer &&
            std::find(difficulties.begin(), difficulties.end(), seat.difficulty) == difficulties.end()) {
            difficulties.push_back(seat.difficulty);
        }
    }
    if (difficulties.empty()) {
        return std::string();
    }
    const auto rank = [](const std::string& difficulty) {
        return static_cast<std::size_t>(std::find(difficultyOrder.begin(), difficultyOrder.end(), difficulty) -
                                        difficultyOrder.begin());
    };
    std::sort(difficulties.begin(), difficulties.end(), [&rank](const std::string& left, const std::string& right) {
        return rank(left) < rank(right);
    });
    std::string text;
    for (const std::string& difficulty: difficulties) {
        if (!text.empty()) {
            text.push_back('/');
        }
        // "hard": "Hard".
        std::string word = difficulty.empty() ? std::string("Medium") : difficulty;
        if (word.front() >= 'a' && word.front() <= 'z') {
            word.front() = static_cast<char>(word.front() - 'a' + 'A');
        }
        text.append(word);
    }
    text.append(" AI");
    return text;
}

std::string_view BotRoomName::mapTitle(std::string_view mapName) const {
    while (!mapName.empty() && mapName.back() == ' ') {
        mapName.remove_suffix(1);
    }
    const std::size_t lastSpace = mapName.rfind(' ');
    if (lastSpace != std::string_view::npos && isPlayerCount(mapName.substr(lastSpace + 1))) {
        mapName = mapName.substr(0, lastSpace);
        while (!mapName.empty() && mapName.back() == ' ') {
            mapName.remove_suffix(1);
        }
    }
    return mapName;
}

bool BotRoomName::isPlayerCount(std::string_view word) const {
    if (word.size() < 3 || word.front() != '(' || word.back() != ')') {
        return false;
    }
    for (const char character: word.substr(1, word.size() - 2)) {
        if (character < '0' || character > '9') {
            return false;
        }
    }
    return true;
}

std::size_t BotRoomName::characterCount(std::string_view text) const {
    std::size_t characters = 0;
    for (const char byte: text) {
        // Every byte but a continuation byte (10xxxxxx) starts a character.
        if ((static_cast<unsigned char>(byte) & 0xC0) != 0x80) {
            ++characters;
        }
    }
    return characters;
}

std::string_view BotRoomName::firstCharacters(std::string_view text, std::size_t characters) const {
    std::size_t seen = 0;
    for (std::size_t index = 0; index < text.size(); ++index) {
        if ((static_cast<unsigned char>(text.at(index)) & 0xC0) != 0x80) {
            if (seen == characters) {
                return text.substr(0, index);
            }
            ++seen;
        }
    }
    return text;
}
