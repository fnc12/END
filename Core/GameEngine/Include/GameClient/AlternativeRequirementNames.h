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

// GeneralsX @bugfix fnc12 15/12/2026 The "Requires:" line of a build button's tooltip names every alternative of an
// "or" prerequisite once (owner's report, 15/12/2026: "Requires: Arms Dealer or Arms Dealer"). An INI line
// "Object = A B C" is one prerequisite that any of A, B or C satisfies; EA's ProductionPrerequisite::getRequiresList
// named only the last two of them, and two templates of the same display name (the GLA generals' Arms Dealers) came
// out as the same word twice. ProductionPrerequisite adds the display names of the chain in order; this class keeps
// the first of each name and joins them with EA's own "or" word (CONTROLBAR:OrRequirement): "A or B or C".
// Standalone (no engine types): Tests/Catch2/alternative_requirement_names_tests.cpp.

#pragma once

#include <string>
#include <string_view>
#include <vector>

class AlternativeRequirementNames {
  public:
    // The next alternative's display name; a name already added is skipped.
    void add(std::wstring_view displayName);

    // The names in the order they were added, joined as EA joined two of them: "A or B or C" (orWord is "or").
    std::wstring text(std::wstring_view orWord) const;

  private:
    std::vector<std::wstring> displayNames;
};
