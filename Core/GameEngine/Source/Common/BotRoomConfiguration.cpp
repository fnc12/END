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

#include "Common/BotRoomConfiguration.h"

#include <cctype>

bool BotRoomConfiguration::parse(std::string_view name) {
    std::string lower;
    for (const char character: name) {
        lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(character))));
    }
    const std::size_t dash = lower.find('-');
    if (dash == std::string::npos) {
        return false;
    }
    const std::string modeText = lower.substr(0, dash);
    const std::string difficultyText = lower.substr(dash + 1);
    if (difficultyText != "easy" && difficultyText != "medium" && difficultyText != "hard") {
        return false;
    }
    if (modeText == "1v1") {
        roomMode = Mode::oneVersusOne;
    } else if (modeText == "2v2") {
        roomMode = Mode::twoVersusTwo;
    } else if (modeText == "ffa") {
        roomMode = Mode::freeForAll;
    } else {
        return false;
    }
    roomDifficulty = difficultyText;
    return true;
}

BotRoomConfiguration::Mode BotRoomConfiguration::mode() const {
    return roomMode;
}

const std::string& BotRoomConfiguration::difficulty() const {
    return roomDifficulty;
}

std::string BotRoomConfiguration::name() const {
    switch (roomMode) {
        case Mode::oneVersusOne:
            return "1v1-" + roomDifficulty;
        case Mode::twoVersusTwo:
            return "2v2-" + roomDifficulty;
        case Mode::freeForAll:
            return "ffa-" + roomDifficulty;
    }
    return std::string();
}

int BotRoomConfiguration::humans() const {
    return 2;
}

std::string BotRoomConfiguration::computerPlayers() const {
    if (roomMode == Mode::oneVersusOne) {
        return roomDifficulty;
    }
    return roomDifficulty + ";" + roomDifficulty + ";" + roomDifficulty;
}

std::string BotRoomConfiguration::slots() const {
    // Slot 0 the host, slot 1 the person, then the computers.
    if (roomMode == Mode::twoVersusTwo) {
        // The person's army and start stay the person's choice; the ally on team 1, the opponents on team 2.
        return "Observer;::1;Random:0:1;Random:0:2;Random:0:2";
    }
    return "Observer";
}
