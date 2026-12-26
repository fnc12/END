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

#include "Common/CommandLineFlagName.h"

#include <string>

TEST_CASE("CommandLineFlagName", "[matches]") {
    SECTION("the same letters, their case aside") {
        const auto [argument, flagName] = GENERATE(table<std::string, std::string>({
            {"-win", "-win"},
            {"-WIN", "-win"},
            {"-noShellMap", "-noshellmap"},
            {"-testmapai", "-testMapAI"},
        }));
        CHECK(CommandLineFlagName::matches(argument, flagName));
    }
    SECTION("other letters or a part of the name") {
        const auto [argument, flagName] = GENERATE(table<std::string, std::string>({
            {"-wi", "-win"},
            {"-window", "-win"},
            {"-testMapA", "-testMapAI"},
            {"--win", "-win"},
            {"", "-win"},
        }));
        CHECK_FALSE(CommandLineFlagName::matches(argument, flagName));
    }
}
