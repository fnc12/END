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


// A map object owned by a start position (originalOwner "teamStart<N>", Common/StartPositionOwner.h) may also carry
// the property objectForSide: the side it is for, as PlayerTemplate.ini names it (Side = America, China, GLA, ...).
// Such an object is created at map load only when the player who starts at N is of that side, and is left out
// otherwise, the way an object of a start position nobody takes is (GameLogic::startNewGame). So a map can hold one
// variant of a base per side at the same start position, and each player gets the variant of their side. An object
// without the property (or with it empty) is for every side: maps without it load exactly as before.
// Standalone (no engine types): Tests/Catch2/start_position_side_rule_tests.cpp.

#pragma once

#include <string_view>

class StartPositionSideRule {
  public:
    // Whether an object whose objectForSide is `objectForSide` ("" none) is created for a player of side
    // `playerSide`. Sides are compared exactly, as the game names them.
    bool isCreatedFor(std::string_view objectForSide, std::string_view playerSide) const;
};
