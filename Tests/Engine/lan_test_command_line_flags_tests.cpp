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

#include "GlobalDataOwner.h"

#include "Common/BotRoomConfiguration.h"
#include "Common/CommandLineArguments.h"
#include "Common/GlobalData.h"
#include "Common/LanTestCommandLineFlags.h"
#include "Common/LanTestSettings.h"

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
}

TEST_CASE("LanTestCommandLineFlags", "[constructor]") {
    GlobalDataOwner globalDataOwner;
    LanTestSettings lanTestSettings;

    LanTestCommandLineFlags lanTestCommandLineFlags(lanTestSettings, globalDataOwner.globalData());

    CHECK(lanTestSettings.role == LanTestRole::none);
    CHECK(lanTestSettings.players == 2);
}

TEST_CASE("LanTestCommandLineFlags", "[parse]") {
    GlobalDataOwner globalDataOwner;
    GlobalData& globalData = globalDataOwner.globalData();
    LanTestSettings lanTestSettings;
    LanTestCommandLineFlags lanTestCommandLineFlags(lanTestSettings, globalData);

    SECTION("-lanTest: the role, no shell map, no intro") {
        const auto [role, expectedRole] = GENERATE(table<std::string, LanTestRole>({
            {"host", LanTestRole::host},
            {"join", LanTestRole::join},
            {"other", LanTestRole::none},
        }));
        globalData.m_shellMapOn = TRUE;
        globalData.m_playIntro = TRUE;
        globalData.m_playSizzle = TRUE;
        std::vector<std::string> texts = {"-lanTest", role};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(lanTestCommandLineFlags.parse("-lanTest", arguments));

        CHECK(lanTestSettings.role == expectedRole);
        CHECK_FALSE(globalData.m_shellMapOn);
        CHECK_FALSE(globalData.m_playIntro);
        CHECK_FALSE(globalData.m_playSizzle);
        CHECK(arguments.consumedCount() == 2);
    }
    SECTION("-lanTest without a role: nothing changes") {
        globalData.m_shellMapOn = TRUE;
        std::vector<std::string> texts = {"-lanTest"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(lanTestCommandLineFlags.parse("-lanTest", arguments));

        CHECK(lanTestSettings.role == LanTestRole::none);
        CHECK(globalData.m_shellMapOn);
        CHECK(arguments.consumedCount() == 1);
    }
    SECTION("a flag of a text: the argument as it is") {
        const auto [flag, setting] = GENERATE(table<std::string, AsciiString LanTestSettings::*>({
            {"-lanTestName", &LanTestSettings::name},
            {"-lanTestMap", &LanTestSettings::map},
            {"-lanTestAI", &LanTestSettings::ai},
            {"-lanTestSlots", &LanTestSettings::slots},
            {"-lanTestLocalIP", &LanTestSettings::localIP},
            {"-lanTestJoinIP", &LanTestSettings::joinIP},
            {"-lanTestEndBuild", &LanTestSettings::endBuild},
            {"-lanTestCount", &LanTestSettings::count},
            {"-lanTestSignIn", &LanTestSettings::signIn},
        }));
        std::vector<std::string> texts = {flag, "a;b"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(lanTestCommandLineFlags.parse(flag, arguments));

        CHECK(lanTestSettings.*setting == "a;b");
        CHECK(arguments.consumedCount() == 2);
    }
    SECTION("a flag of a number: the number") {
        const auto [flag, setting] = GENERATE(table<std::string, Int LanTestSettings::*>({
            {"-lanTestPlayers", &LanTestSettings::players},
            {"-lanTestSeed", &LanTestSettings::seed},
            {"-lanTestFrames", &LanTestSettings::frames},
            {"-lanTestCRCInterval", &LanTestSettings::crcInterval},
            {"-lanTestTimeout", &LanTestSettings::timeoutSeconds},
        }));
        std::vector<std::string> texts = {flag, "42"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(lanTestCommandLineFlags.parse(flag, arguments));

        CHECK(lanTestSettings.*setting == 42);
        CHECK(arguments.consumedCount() == 2);
    }
    SECTION("a flag of a number with no number: the setting unchanged, an error") {
        std::vector<std::string> texts = {"-lanTestFrames", "x"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(lanTestCommandLineFlags.parse("-lanTestFrames", arguments));

        CHECK(lanTestSettings.frames == 900);
        CHECK(arguments.errors() == std::vector<std::string>{"-lanTestFrames 'x' is not a number"});
    }
    SECTION("a switch: on, no argument read") {
        const auto [flag, setting] = GENERATE(table<std::string, Bool LanTestSettings::*>({
            {"-lanTestBot", &LanTestSettings::bot},
            {"-lanTestQuit", &LanTestSettings::quitWhenDone},
            {"-lanTestSurrender", &LanTestSettings::surrender},
        }));
        std::vector<std::string> texts = {flag, "next"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(lanTestCommandLineFlags.parse(flag, arguments));

        CHECK(lanTestSettings.*setting);
        CHECK(arguments.consumedCount() == 1);
    }
    SECTION("-botRoom: the host settings of the room") {
        std::vector<std::string> texts = {"-botRoom", "1v1-hard"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);
        BotRoomConfiguration configuration;
        REQUIRE(configuration.parse("1v1-hard"));

        CHECK(lanTestCommandLineFlags.parse("-botRoom", arguments));

        CHECK(lanTestSettings.botRoom == "1v1-hard");
        CHECK(lanTestSettings.botRoomValid);
        CHECK(lanTestSettings.role == LanTestRole::host);
        CHECK(lanTestSettings.players == configuration.humans());
        CHECK(lanTestSettings.ai == configuration.computerPlayers().c_str());
        CHECK(lanTestSettings.slots == configuration.slots().c_str());
        CHECK(lanTestSettings.frames == 0);
        CHECK(lanTestSettings.timeoutSeconds == 0);
        CHECK(lanTestSettings.dedicatedHost);
        CHECK(lanTestSettings.signIn == "stored");
        CHECK(arguments.consumedCount() == 2);
    }
    SECTION("-botRoom keeps a sign-in given before it") {
        lanTestSettings.signIn = "telegram";
        std::vector<std::string> texts = {"-botRoom", "1v1-hard"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(lanTestCommandLineFlags.parse("-botRoom", arguments));

        CHECK(lanTestSettings.signIn == "telegram");
    }
    SECTION("-botRoom of no room: not valid, the other settings unchanged") {
        std::vector<std::string> texts = {"-botRoom", "nonsense"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(lanTestCommandLineFlags.parse("-botRoom", arguments));

        CHECK(lanTestSettings.botRoom == "nonsense");
        CHECK_FALSE(lanTestSettings.botRoomValid);
        CHECK(lanTestSettings.role == LanTestRole::none);
        CHECK(lanTestSettings.frames == 900);
        CHECK(arguments.consumedCount() == 2);
    }
    SECTION("-botRoom without a room: nothing changes") {
        std::vector<std::string> texts = {"-botRoom"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(lanTestCommandLineFlags.parse("-botRoom", arguments));

        CHECK(lanTestSettings.botRoom.isEmpty());
        CHECK(lanTestSettings.botRoomValid);
        CHECK(arguments.consumedCount() == 1);
    }
    SECTION("a flag that is no LAN test flag: false, nothing read") {
        std::vector<std::string> texts = {"-lanNamesCheck"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK_FALSE(lanTestCommandLineFlags.parse("-lanNamesCheck", arguments));

        CHECK(arguments.consumedCount() == 1);
    }
}
