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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/TestMapAIDifficulties.h"

#include "Common/TestMapListParser.h"

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

TestMapAIDifficulties::TestMapAIDifficulties(const AsciiString& aiDifficulty,
                                             const TestMapListParser& testMapListParser) :
    aiDifficulty(aiDifficulty), testMapListParser(testMapListParser) {}

Int TestMapAIDifficulties::ofSlot(std::size_t aiIndex) const {
    const std::vector<std::string> difficulties = this->testMapListParser.items(this->aiDifficulty.str());
    if (difficulties.empty()) {
        return 1;
    }
    return this->difficultyOf(difficulties.at(std::min(aiIndex, difficulties.size() - 1)));
}

Int TestMapAIDifficulties::difficultyOf(std::string_view word) const {
    std::string lowerWord;
    for (const char character: word) {
        lowerWord.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(character))));
    }
    if (lowerWord == "easy") {
        return 0;
    }
    if (lowerWord == "hard" || lowerWord == "brutal") {
        return 2;
    }
    return 1;
}
