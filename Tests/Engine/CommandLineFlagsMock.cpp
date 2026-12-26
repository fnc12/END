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

#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "CommandLineFlagsMock.h"

#include "Common/CommandLineArguments.h"

bool CommandLineFlagsMock::parse(std::string_view flag, CommandLineArguments& arguments) {
    const std::string flagText(flag);
    this->calls.push_back(ParseCall{flagText, arguments.remaining()});
    if (const auto textFlag = this->textFlags.find(flagText); textFlag != this->textFlags.end()) {
        for (std::size_t argumentIndex = 0; argumentIndex < textFlag->second; ++argumentIndex) {
            arguments.next();
        }
        return true;
    }
    if (this->integerFlags.contains(flagText)) {
        arguments.nextInteger();
        return true;
    }
    return false;
}
