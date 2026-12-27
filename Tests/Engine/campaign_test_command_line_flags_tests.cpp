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

#include "Common/CampaignTestCommandLineFlags.h"
#include "Common/CampaignTestSettings.h"
#include "Common/CommandLineArguments.h"
#include "Common/GameCommon.h"
#include "Common/GlobalData.h"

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

TEST_CASE("CampaignTestCommandLineFlags", "[constructor]") {
    GlobalDataOwner globalDataOwner;
    CampaignTestSettings campaignTestSettings;

    CampaignTestCommandLineFlags campaignTestCommandLineFlags(campaignTestSettings, globalDataOwner.globalData());

    CHECK(campaignTestSettings.campaign.isEmpty());
    CHECK(campaignTestSettings.difficulty == 1);
}

TEST_CASE("CampaignTestCommandLineFlags", "[parse]") {
    GlobalDataOwner globalDataOwner;
    GlobalData& globalData = globalDataOwner.globalData();
    CampaignTestSettings campaignTestSettings;
    CampaignTestCommandLineFlags campaignTestCommandLineFlags(campaignTestSettings, globalData);

    SECTION("-campaignTest: the campaign, no shell map, no intro") {
        globalData.m_shellMapOn = TRUE;
        globalData.m_playIntro = TRUE;
        globalData.m_playSizzle = TRUE;
        std::vector<std::string> texts = {"-campaignTest", "USA"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(campaignTestCommandLineFlags.parse("-campaignTest", arguments));

        CHECK(campaignTestSettings.campaign == "USA");
        CHECK_FALSE(globalData.m_shellMapOn);
        CHECK_FALSE(globalData.m_playIntro);
        CHECK_FALSE(globalData.m_playSizzle);
        CHECK(arguments.consumedCount() == 2);
    }
    SECTION("-campaignTest without a campaign: nothing changes") {
        globalData.m_shellMapOn = TRUE;
        std::vector<std::string> texts = {"-campaignTest"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(campaignTestCommandLineFlags.parse("-campaignTest", arguments));

        CHECK(campaignTestSettings.campaign.isEmpty());
        CHECK(globalData.m_shellMapOn);
        CHECK(arguments.consumedCount() == 1);
    }
    SECTION("a flag of a number: the number") {
        const auto [flag, setting] = GENERATE(table<std::string, Int CampaignTestSettings::*>({
            {"-campaignTestMission", &CampaignTestSettings::firstMission},
            {"-campaignTestMissions", &CampaignTestSettings::missions},
            {"-campaignTestFrames", &CampaignTestSettings::frames},
            {"-campaignTestSeed", &CampaignTestSettings::seed},
        }));
        std::vector<std::string> texts = {flag, "42"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(campaignTestCommandLineFlags.parse(flag, arguments));

        CHECK(campaignTestSettings.*setting == 42);
        CHECK(arguments.consumedCount() == 2);
    }
    SECTION("a flag of a number with no number: the setting unchanged, an error") {
        std::vector<std::string> texts = {"-campaignTestFrames", "x"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(campaignTestCommandLineFlags.parse("-campaignTestFrames", arguments));

        CHECK(campaignTestSettings.frames == 300);
        CHECK(arguments.errors() == std::vector<std::string>{"-campaignTestFrames 'x' is not a number"});
    }
    SECTION("-campaignTestDifficulty: easy, hard, anything else normal") {
        const auto [difficulty, expectedDifficulty] = GENERATE(table<std::string, Int>({
            {"easy", DIFFICULTY_EASY},
            {"hard", DIFFICULTY_HARD},
            {"normal", DIFFICULTY_NORMAL},
            {"other", DIFFICULTY_NORMAL},
        }));
        campaignTestSettings.difficulty = -1;
        std::vector<std::string> texts = {"-campaignTestDifficulty", difficulty};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(campaignTestCommandLineFlags.parse("-campaignTestDifficulty", arguments));

        CHECK(campaignTestSettings.difficulty == expectedDifficulty);
        CHECK(arguments.consumedCount() == 2);
    }
    SECTION("-campaignTestDifficulty without a difficulty: unchanged") {
        std::vector<std::string> texts = {"-campaignTestDifficulty"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(campaignTestCommandLineFlags.parse("-campaignTestDifficulty", arguments));

        CHECK(campaignTestSettings.difficulty == 1);
    }
    SECTION("-campaignTestQuit: on, no argument read") {
        std::vector<std::string> texts = {"-campaignTestQuit", "next"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(campaignTestCommandLineFlags.parse("-campaignTestQuit", arguments));

        CHECK(campaignTestSettings.quitWhenDone);
        CHECK(arguments.consumedCount() == 1);
    }
    SECTION("a flag that is no campaign test flag: false, nothing read") {
        std::vector<std::string> texts = {"-testMap"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK_FALSE(campaignTestCommandLineFlags.parse("-testMap", arguments));

        CHECK(arguments.consumedCount() == 1);
    }
}
