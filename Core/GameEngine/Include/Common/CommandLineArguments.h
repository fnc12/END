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

#include "Common/AsciiString.h"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The arguments after one command line flag, as its handler reads them: the next one as text or as a number, one at a
// time. What the handler read is what the flag consumed (consumedCount). A number must be the whole argument: anything
// else is an error (errors), and the setting it was meant for stays as it was.
class CommandLineArguments {
  public:
    // arguments: the process's arguments without the executable's name, each a C string as the process got it;
    // flagIndex: the flag's place among them.
    CommandLineArguments(std::span<char* const> arguments, std::size_t flagIndex);

    // How many arguments after the flag are not read yet.
    std::size_t remaining() const;

    // The next argument, not read; none when no argument is left.
    std::optional<std::string_view> peek() const;

    // Whether the next argument begins with a digit, for a flag whose number may be left out.
    bool nextStartsWithDigit() const;

    // Reads the next argument; none when no argument is left.
    std::optional<std::string_view> next();

    // Reads the next argument into setting; false (setting unchanged) when no argument is left.
    bool readText(AsciiString& setting);

    // Reads the next argument as a whole decimal integer; none when no argument is left or it is no such number (an
    // error then, the argument still read).
    std::optional<Int> nextInteger();

    // The next argument as a whole decimal integer, not read; none when no argument is left or it is no such number
    // (an error then).
    std::optional<Int> peekInteger();

    // Reads the next argument as an integer into setting; false (setting unchanged) when there is none or it is no
    // number.
    bool readInteger(Int& setting);

    // Reads the next argument as a whole decimal number with a fraction or without one; none when no argument is left
    // or it is no such number (an error then, the argument still read).
    std::optional<double> nextDouble();

    // The flag and the arguments read after it.
    std::size_t consumedCount() const;

    // A line for each argument that should have been a number and was not.
    const std::vector<std::string>& errors() const;

  private:
    std::optional<Int> integerAt(std::size_t argumentIndex);
    void addNotANumberError(std::size_t argumentIndex);

    std::span<char* const> arguments{};
    std::size_t flagIndex = 0;
    std::size_t nextIndex = 0;
    std::vector<std::string> errorTexts;
};
