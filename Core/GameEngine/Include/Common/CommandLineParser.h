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

#include "Common/STLTypedefs.h"

#include <functional>
#include <initializer_list>
#include <iosfwd>
#include <span>

class CommandLineFlags;

// One pass over the process's arguments: each argument not parsed yet is looked for in the flag groups, in their
// order; the first group that knows it handles it, and the flag and what its handler read are parsed.
class CommandLineParser {
  public:
    // arguments: the process's arguments without the executable's name; parsedArguments: one entry per argument,
    // kept from one pass to the next; errorStream: where a flag's bad arguments are reported.
    CommandLineParser(std::span<char* const> arguments, BoolVector& parsedArguments, std::ostream& errorStream);

    void parse(std::initializer_list<std::reference_wrapper<CommandLineFlags>> flagGroups);

  private:
    std::span<char* const> arguments{};
    BoolVector& parsedArguments;
    std::ostream& errorStream;
};
