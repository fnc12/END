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
#include <catch2/generators/catch_generators.hpp>

#include "Common/CommandLineArguments.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {
    // The C strings of texts, as the process's arguments are; texts must outlive them.
    std::vector<char*> argumentPointers(std::vector<std::string>& texts) {
        std::vector<char*> pointers;
        for (std::string& text: texts) {
            pointers.push_back(text.data());
        }
        return pointers;
    }
}

TEST_CASE("CommandLineArguments", "[constructor]") {
    std::vector<std::string> texts = {"-first", "-xres", "800"};
    const std::vector<char*> pointers = argumentPointers(texts);

    const CommandLineArguments arguments(pointers, 1);

    CHECK(arguments.remaining() == 1);
    CHECK(arguments.consumedCount() == 1);
    CHECK(arguments.errors().empty());
}

TEST_CASE("CommandLineArguments", "[remaining]") {
    std::vector<std::string> texts = {"-flag", "one", "two"};
    const std::vector<char*> pointers = argumentPointers(texts);

    SECTION("the arguments after the flag") {
        const CommandLineArguments arguments(pointers, 0);
        CHECK(arguments.remaining() == 2);
    }
    SECTION("fewer after a read") {
        CommandLineArguments arguments(pointers, 0);
        arguments.next();
        CHECK(arguments.remaining() == 1);
    }
    SECTION("none after the last argument") {
        const CommandLineArguments arguments(pointers, 2);
        CHECK(arguments.remaining() == 0);
    }
}

TEST_CASE("CommandLineArguments", "[peek]") {
    std::vector<std::string> texts = {"-flag", "value"};
    const std::vector<char*> pointers = argumentPointers(texts);

    SECTION("the next argument, not read") {
        const CommandLineArguments arguments(pointers, 0);
        CHECK(arguments.peek() == std::optional<std::string_view>("value"));
        CHECK(arguments.consumedCount() == 1);
    }
    SECTION("none at the end") {
        const CommandLineArguments arguments(pointers, 1);
        CHECK(arguments.peek() == std::nullopt);
    }
}

TEST_CASE("CommandLineArguments", "[nextStartsWithDigit]") {
    const auto [argument, startsWithDigit] = GENERATE(table<std::string, bool>({
        {"16", true},
        {"0.5", true},
        {"9x", true},
        {"-1", false},
        {"x", false},
        {"", false},
    }));
    std::vector<std::string> texts = {"-flag", argument};
    const std::vector<char*> pointers = argumentPointers(texts);

    SECTION("the next argument's first character") {
        const CommandLineArguments arguments(pointers, 0);
        CHECK(arguments.nextStartsWithDigit() == startsWithDigit);
        CHECK(arguments.consumedCount() == 1);
    }
    SECTION("false with no argument left") {
        const CommandLineArguments arguments(pointers, 1);
        CHECK_FALSE(arguments.nextStartsWithDigit());
    }
}

TEST_CASE("CommandLineArguments", "[next]") {
    std::vector<std::string> texts = {"-flag", "one", "two"};
    const std::vector<char*> pointers = argumentPointers(texts);

    SECTION("the arguments one after another, each consumed") {
        CommandLineArguments arguments(pointers, 0);
        CHECK(arguments.next() == std::optional<std::string_view>("one"));
        CHECK(arguments.consumedCount() == 2);
        CHECK(arguments.next() == std::optional<std::string_view>("two"));
        CHECK(arguments.consumedCount() == 3);
    }
    SECTION("none at the end, nothing consumed") {
        CommandLineArguments arguments(pointers, 2);
        CHECK(arguments.next() == std::nullopt);
        CHECK(arguments.consumedCount() == 1);
    }
}

TEST_CASE("CommandLineArguments", "[readText]") {
    std::vector<std::string> texts = {"-testMap", "Maps/Test/Test.map"};
    const std::vector<char*> pointers = argumentPointers(texts);
    AsciiString setting = "before";

    SECTION("the next argument into the setting") {
        CommandLineArguments arguments(pointers, 0);
        CHECK(arguments.readText(setting));
        CHECK(setting == "Maps/Test/Test.map");
        CHECK(arguments.consumedCount() == 2);
    }
    SECTION("the setting unchanged with no argument left") {
        CommandLineArguments arguments(pointers, 1);
        CHECK_FALSE(arguments.readText(setting));
        CHECK(setting == "before");
        CHECK(arguments.consumedCount() == 1);
    }
}

TEST_CASE("CommandLineArguments", "[nextInteger]") {
    SECTION("a whole integer") {
        const auto [text, value] = GENERATE(table<std::string, Int>({
            {"0", 0},
            {"800", 800},
            {"-1", -1},
            {"2147483647", 2147483647},
        }));
        std::vector<std::string> texts = {"-xres", text};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(arguments.nextInteger() == std::optional<Int>(value));
        CHECK(arguments.consumedCount() == 2);
        CHECK(arguments.errors().empty());
    }
    SECTION("no number: an error, the argument consumed") {
        const std::string text = GENERATE(as<std::string>{}, "abc", "12abc", " 5", "+5", "1.5", "", "2147483648");
        std::vector<std::string> texts = {"-xres", text};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(arguments.nextInteger() == std::nullopt);
        CHECK(arguments.consumedCount() == 2);
        CHECK(arguments.errors() == std::vector<std::string>{"-xres '" + text + "' is not a number"});
    }
    SECTION("no argument left: none, no error") {
        std::vector<std::string> texts = {"-xres"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(arguments.nextInteger() == std::nullopt);
        CHECK(arguments.consumedCount() == 1);
        CHECK(arguments.errors().empty());
    }
}

TEST_CASE("CommandLineArguments", "[peekInteger]") {
    SECTION("the next argument's integer, not consumed") {
        std::vector<std::string> texts = {"-fullVersion", "1"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(arguments.peekInteger() == std::optional<Int>(1));
        CHECK(arguments.consumedCount() == 1);
        CHECK(arguments.errors().empty());
    }
    SECTION("no number: an error, nothing consumed") {
        std::vector<std::string> texts = {"-fullVersion", "-win"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(arguments.peekInteger() == std::nullopt);
        CHECK(arguments.consumedCount() == 1);
        CHECK(arguments.errors() == std::vector<std::string>{"-fullVersion '-win' is not a number"});
    }
    SECTION("no argument left: none, no error") {
        std::vector<std::string> texts = {"-fullVersion"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(arguments.peekInteger() == std::nullopt);
        CHECK(arguments.errors().empty());
    }
}

TEST_CASE("CommandLineArguments", "[readInteger]") {
    Int setting = 7;

    SECTION("the number into the setting") {
        std::vector<std::string> texts = {"-seed", "42"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(arguments.readInteger(setting));
        CHECK(setting == 42);
        CHECK(arguments.consumedCount() == 2);
    }
    SECTION("no number: the setting unchanged, an error") {
        std::vector<std::string> texts = {"-seed", "x"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK_FALSE(arguments.readInteger(setting));
        CHECK(setting == 7);
        CHECK(arguments.consumedCount() == 2);
        CHECK(arguments.errors().size() == 1);
    }
    SECTION("no argument left: the setting unchanged") {
        std::vector<std::string> texts = {"-seed"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK_FALSE(arguments.readInteger(setting));
        CHECK(setting == 7);
        CHECK(arguments.consumedCount() == 1);
        CHECK(arguments.errors().empty());
    }
}

TEST_CASE("CommandLineArguments", "[nextDouble]") {
    SECTION("a number with a fraction or without one") {
        const auto [text, value] = GENERATE(table<std::string, double>({
            {"16", 16.0},
            {"0.5", 0.5},
            {"33.25", 33.25},
        }));
        std::vector<std::string> texts = {"-logicProfile", text};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(arguments.nextDouble() == std::optional<double>(value));
        CHECK(arguments.consumedCount() == 2);
        CHECK(arguments.errors().empty());
    }
    SECTION("no number: an error, the argument consumed") {
        const std::string text = GENERATE(as<std::string>{}, "abc", "5ms", "", "inf", "nan");
        std::vector<std::string> texts = {"-logicProfile", text};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(arguments.nextDouble() == std::nullopt);
        CHECK(arguments.consumedCount() == 2);
        CHECK(arguments.errors() == std::vector<std::string>{"-logicProfile '" + text + "' is not a number"});
    }
    SECTION("no argument left: none, no error") {
        std::vector<std::string> texts = {"-logicProfile"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(arguments.nextDouble() == std::nullopt);
        CHECK(arguments.errors().empty());
    }
}

TEST_CASE("CommandLineArguments", "[consumedCount]") {
    std::vector<std::string> texts = {"-a", "-RunAhead", "10", "20", "-b"};
    const std::vector<char*> pointers = argumentPointers(texts);
    CommandLineArguments arguments(pointers, 1);

    SECTION("only the flag before a read") {
        CHECK(arguments.consumedCount() == 1);
    }
    SECTION("the flag and each argument read") {
        arguments.nextInteger();
        arguments.nextInteger();
        CHECK(arguments.consumedCount() == 3);
    }
    SECTION("a peek consumes nothing") {
        arguments.peek();
        arguments.peekInteger();
        CHECK(arguments.consumedCount() == 1);
    }
}

TEST_CASE("CommandLineArguments", "[errors]") {
    std::vector<std::string> texts = {"-RunAhead", "a", "b"};
    const std::vector<char*> pointers = argumentPointers(texts);
    CommandLineArguments arguments(pointers, 0);

    SECTION("none before a read") {
        CHECK(arguments.errors().empty());
    }
    SECTION("one line per bad number, in order") {
        arguments.nextInteger();
        arguments.nextInteger();
        CHECK(arguments.errors() ==
              std::vector<std::string>{"-RunAhead 'a' is not a number", "-RunAhead 'b' is not a number"});
    }
}
