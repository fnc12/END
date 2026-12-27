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

#include "CommandLineFlagsMock.h"

#include "Common/CommandLineParser.h"

#include <sstream>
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

    using ParseCall = CommandLineFlagsMock::ParseCall;
    using Calls = std::vector<CommandLineFlagsMock::Call>;
}

TEST_CASE("CommandLineParser", "[constructor]") {
    std::vector<std::string> texts = {"-win"};
    const std::vector<char*> pointers = argumentPointers(texts);
    BoolVector parsedArguments;
    std::ostringstream errorStream;

    CommandLineParser commandLineParser(pointers, parsedArguments, errorStream);

    CHECK(parsedArguments.empty());
    CHECK(errorStream.str().empty());
}

TEST_CASE("CommandLineParser", "[parse]") {
    BoolVector parsedArguments;
    std::ostringstream errorStream;
    CommandLineFlagsMock firstFlags;
    CommandLineFlagsMock secondFlags;

    SECTION("a known flag and what it read are parsed, the rest is looked for in every group") {
        std::vector<std::string> texts = {"-map", "a.map", "loose", "-win"};
        const std::vector<char*> pointers = argumentPointers(texts);
        firstFlags.textFlags = {{"-map", 1}};
        secondFlags.textFlags = {{"-win", 0}};
        CommandLineParser commandLineParser(pointers, parsedArguments, errorStream);

        commandLineParser.parse({firstFlags, secondFlags});

        CHECK(firstFlags.calls == Calls{ParseCall{"-map", 3}, ParseCall{"loose", 1}, ParseCall{"-win", 0}});
        CHECK(secondFlags.calls == Calls{ParseCall{"loose", 1}, ParseCall{"-win", 0}});
        CHECK(parsedArguments == BoolVector{TRUE, TRUE, FALSE, TRUE});
        CHECK(errorStream.str().empty());
    }
    SECTION("the first group that knows a flag handles it") {
        std::vector<std::string> texts = {"-win"};
        const std::vector<char*> pointers = argumentPointers(texts);
        firstFlags.textFlags = {{"-win", 0}};
        secondFlags.textFlags = {{"-win", 0}};
        CommandLineParser commandLineParser(pointers, parsedArguments, errorStream);

        commandLineParser.parse({firstFlags, secondFlags});

        CHECK(firstFlags.calls == Calls{ParseCall{"-win", 0}});
        CHECK(secondFlags.calls.empty());
        CHECK(parsedArguments == BoolVector{TRUE});
    }
    SECTION("an argument parsed by an earlier pass is skipped") {
        std::vector<std::string> texts = {"-mod", "x", "-win"};
        const std::vector<char*> pointers = argumentPointers(texts);
        parsedArguments = {TRUE, TRUE};
        firstFlags.textFlags = {{"-win", 0}};
        CommandLineParser commandLineParser(pointers, parsedArguments, errorStream);

        commandLineParser.parse({firstFlags});

        CHECK(firstFlags.calls == Calls{ParseCall{"-win", 0}});
        CHECK(parsedArguments == BoolVector{TRUE, TRUE, TRUE});
    }
    SECTION("--flag is -flag") {
        std::vector<std::string> texts = {"--win", "-"};
        const std::vector<char*> pointers = argumentPointers(texts);
        firstFlags.textFlags = {{"-win", 0}};
        CommandLineParser commandLineParser(pointers, parsedArguments, errorStream);

        commandLineParser.parse({firstFlags});

        CHECK(firstFlags.calls == Calls{ParseCall{"-win", 1}, ParseCall{"-", 0}});
        CHECK(parsedArguments == BoolVector{TRUE, FALSE});
    }
    SECTION("a bad number is reported, its argument still parsed") {
        std::vector<std::string> texts = {"-xres", "wide"};
        const std::vector<char*> pointers = argumentPointers(texts);
        firstFlags.integerFlags = {"-xres"};
        CommandLineParser commandLineParser(pointers, parsedArguments, errorStream);

        commandLineParser.parse({firstFlags});

        CHECK(firstFlags.calls == Calls{ParseCall{"-xres", 1}});
        CHECK(parsedArguments == BoolVector{TRUE, TRUE});
        CHECK(errorStream.str() == "COMMAND_LINE error: -xres 'wide' is not a number\n");
    }
    SECTION("no arguments: nothing is looked for") {
        CommandLineParser commandLineParser({}, parsedArguments, errorStream);

        commandLineParser.parse({firstFlags});

        CHECK(firstFlags.calls.empty());
        CHECK(parsedArguments.empty());
    }
}
