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

#include <string_view>

class CommandLineArguments;

// A group of command line flags: the handler of the flag it knows reads the arguments after it.
class CommandLineFlags {
  public:
    virtual ~CommandLineFlags() = default;

    // Handles flag (without its second leading '-' of a "--flag") when the group knows it, its case aside, and returns
    // true; false for a flag it does not know, nothing read.
    virtual bool parse(std::string_view flag, CommandLineArguments& arguments) = 0;
};
