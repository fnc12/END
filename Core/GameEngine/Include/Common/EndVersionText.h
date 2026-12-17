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

// GeneralsX @feature fnc12 08/12/2026 The text that names an END build, "END 0.1.0 (1a2b3c4d5)": END's version
// (end-version.txt) and the commit it was built from (its first 9 hex digits), "~" in front of the commit when
// the build had uncommitted changes. The main menu's corner, the log, saves (GameState, SaveGameInfo::endVersion)
// and replays show it. Standalone (no engine types): Tests/Catch2/end_version_tests.cpp.

#pragma once

#include <string>
#include <string_view>

class EndVersionText {
  public:
    std::string text(std::string_view version, std::string_view shortHash, bool uncommittedChanges) const;
};
