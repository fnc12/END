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

#include "Common/CommandLineFlags.h"

#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <variant>
#include <vector>

// CommandLineFlags for the tests: records every call in `calls` (the flag copied, and how many arguments were left
// after it) and handles the flags its public fields name.
class CommandLineFlagsMock final : public CommandLineFlags {
  public:
    struct ParseCall {
        std::string flag;
        std::size_t remainingArguments = 0;

        bool operator==(const ParseCall&) const = default;
    };

    using Call = std::variant<ParseCall>;

    std::vector<Call> calls;

    // The flags it knows: each reads that many arguments as text.
    std::map<std::string, std::size_t> textFlags;
    // The flags it knows that read one argument as an integer.
    std::set<std::string> integerFlags;

    bool parse(std::string_view flag, CommandLineArguments& arguments) override;
};
