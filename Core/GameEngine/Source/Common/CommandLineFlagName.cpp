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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/CommandLineFlagName.h"

#include <cstddef>

bool CommandLineFlagName::matches(std::string_view argument, std::string_view flagName) {
    if (argument.size() != flagName.size()) {
        return false;
    }
    for (std::size_t index = 0; index < argument.size(); ++index) {
        if (lowerCase(argument.at(index)) != lowerCase(flagName.at(index))) {
            return false;
        }
    }
    return true;
}

char CommandLineFlagName::lowerCase(char character) {
    if (character >= 'A' && character <= 'Z') {
        return static_cast<char>(character - 'A' + 'a');
    }
    return character;
}
