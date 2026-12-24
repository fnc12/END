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

// -testMapFirstMap <map> (Common/TestMap.h): with -headless, that map (a path as the shell map's,
// Maps\ShellMapMD\ShellMapMD.map) loaded and its first two frames played as a shell game, then cleared, as the game
// plays the shell map before every game: before a test map, and before each replay of -replay.
// "TEST_MAP first_map ..." when it played.
class TestMapFirstMap {
  public:
    explicit TestMapFirstMap(const AsciiString& mapPath);

    // FALSE (and a "TEST_MAP error" line) when the map did not start.
    Bool play() const;

  private:
    AsciiString mapPath;
};
