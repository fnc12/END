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
#include "Common/CommandLineParam.h"

#include <span>
#include <string_view>

// A table of flags, each with a free function that handles it (EA's flags of CommandLine.cpp).
class CommandLineFlagTable : public CommandLineFlags {
  public:
    explicit CommandLineFlagTable(std::span<const CommandLineParam> parameters);

    // The first flag of the table with the name, its case aside.
    bool parse(std::string_view flag, CommandLineArguments& arguments) override;

  private:
    std::span<const CommandLineParam> parameters{};
};
