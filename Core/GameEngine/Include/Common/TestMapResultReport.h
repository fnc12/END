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

#include "Lib/BaseType.h"

#include <string>
#include <vector>

class TestMapPlayerName;

// -testMapResult (Common/TestMap.h): with -headless, the run ends at the frame the game is decided (one alliance left,
// VictoryConditions), and one line at the end gives the result: "TEST_MAP result winner=<player>[;<player>...]
// frame=<n>", the winning alliance's players (TestMapPlayerName) and the frame the game was decided, or "TEST_MAP result
// draw frame=<n>" when the frames ran out first (or no player won). Read only.
class TestMapResultReport {
  public:
    explicit TestMapResultReport(const TestMapPlayerName& testMapPlayerName);

    // Whether the game is decided: one alliance is left (VictoryConditions' end frame is set).
    Bool isDecided() const;

    // The result line; `frame` is the frame the run ended at, the frame of a draw.
    void print(UnsignedInt frame) const;

    // The result line of these winners, with its newline: a draw when there is none.
    std::string line(const std::vector<std::string>& winnerNames, UnsignedInt frame) const;

  private:
    const TestMapPlayerName& testMapPlayerName;
};
