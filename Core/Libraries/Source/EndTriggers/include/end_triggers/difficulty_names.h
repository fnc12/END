/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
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

#include <array>
#include <string_view>

namespace etg {

    // The engine's difficulties, in the order of its GameDifficulty (GameCommon.h), without the DIFFICULTY_ prefix
    // and without DIFFICULTY_COUNT: the name at index i is the enumerator i, as -replayTrace writes them. The lobby
    // shows them as Easy, Medium and Hard (SLOT_EASY_AI, SLOT_MED_AI, SLOT_BRUTAL_AI). The engine has no name list of
    // its own; the game static_asserts that this one has as many names as the enumeration.
    inline constexpr std::array<std::string_view, 3> difficultyNames{
        "EASY",
        "NORMAL",
        "HARD",
    };
}
