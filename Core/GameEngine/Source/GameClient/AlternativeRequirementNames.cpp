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

// GeneralsX @bugfix fnc12 15/12/2026 The alternatives of an "or" prerequisite, each name once
// (GameClient/AlternativeRequirementNames.h).

#include "GameClient/AlternativeRequirementNames.h"

#include <algorithm>

void AlternativeRequirementNames::add(std::wstring_view displayName) {
    if (std::find(this->displayNames.begin(), this->displayNames.end(), displayName) != this->displayNames.end()) {
        return;
    }
    this->displayNames.emplace_back(displayName);
}

std::wstring AlternativeRequirementNames::text(std::wstring_view orWord) const {
    std::wstring result;
    for (const std::wstring& displayName: this->displayNames) {
        if (!result.empty()) {
            result += L' ';
            result += orWord;
            result += L' ';
        }
        result += displayName;
    }
    return result;
}
