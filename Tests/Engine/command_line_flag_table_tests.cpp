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

#include <catch2/catch_test_macros.hpp>

#include "Common/CommandLineArguments.h"
#include "Common/CommandLineFlagTable.h"

#include <array>
#include <string>
#include <vector>

namespace {
    std::vector<char*> argumentPointers(std::vector<std::string>& texts) {
        std::vector<char*> pointers;
        for (std::string& text: texts) {
            pointers.push_back(text.data());
        }
        return pointers;
    }

    // The handlers tell themselves apart by what they read: none, one argument, two.
    void readNothing(CommandLineArguments&) {}

    void readOne(CommandLineArguments& arguments) {
        arguments.next();
    }

    void readTwo(CommandLineArguments& arguments) {
        arguments.next();
        arguments.next();
    }

    constexpr std::array<CommandLineParam, 3> parameters{{
        {"-nothing", readNothing},
        {"-one", readOne},
        {"-two", readTwo},
    }};
}

TEST_CASE("CommandLineFlagTable", "[parse]") {
    std::vector<std::string> texts = {"-flag", "a", "b", "c"};
    const std::vector<char*> pointers = argumentPointers(texts);
    CommandLineFlagTable commandLineFlagTable(parameters);
    CommandLineArguments arguments(pointers, 0);

    SECTION("a flag of the table: its handler reads") {
        CHECK(commandLineFlagTable.parse("-one", arguments));
        CHECK(arguments.consumedCount() == 2);
    }
    SECTION("the flag's case aside") {
        CHECK(commandLineFlagTable.parse("-TWO", arguments));
        CHECK(arguments.consumedCount() == 3);
    }
    SECTION("a handler that reads nothing") {
        CHECK(commandLineFlagTable.parse("-nothing", arguments));
        CHECK(arguments.consumedCount() == 1);
    }
    SECTION("a flag the table does not know: false, nothing read") {
        CHECK_FALSE(commandLineFlagTable.parse("-three", arguments));
        CHECK(arguments.consumedCount() == 1);
    }
}
