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

#pragma once

#include "Common/AsciiString.h"

#include <cstddef>
#include <string_view>

class TestMapListParser;

// -testMapAIDifficulty <easy|medium|hard;...> (Common/TestMap.h): the AI opponents' difficulties in slot order. A slot
// past the list's end takes the list's last difficulty, so one difficulty is every slot's (as before the list); an
// empty list is medium.
class TestMapAIDifficulties {
  public:
    TestMapAIDifficulties(const AsciiString& aiDifficulty, const TestMapListParser& testMapListParser);

    // The difficulty of the AI opponent of that index (0: the first AI slot): 0 easy, 1 medium, 2 hard.
    Int ofSlot(std::size_t aiIndex) const;

    // The difficulty a word names: 0 for "easy", 2 for "hard" or "brutal" (any case), 1 for anything else.
    Int difficultyOf(std::string_view word) const;

  private:
    AsciiString aiDifficulty;
    const TestMapListParser& testMapListParser;
};
