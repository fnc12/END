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

#include "Common/CommandLineArguments.h"
#include "Common/GlobalData.h"
#include "Common/TestMapCommandLineFlags.h"
#include "Common/TestMapSettings.h"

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

TEST_CASE("TestMapCommandLineFlags", "[constructor]") {
    GlobalDataOwner globalDataOwner;
    GlobalData& globalData = globalDataOwner.globalData();
    const TestMapSettings settingsBefore = globalData.m_commandLineData.testMapSettings;

    TestMapCommandLineFlags testMapCommandLineFlags(globalData);

    CHECK(globalData.m_commandLineData.testMapSettings.map == settingsBefore.map);
    CHECK(globalData.m_commandLineData.testMapSettings.frames == settingsBefore.frames);
}

TEST_CASE("TestMapCommandLineFlags", "[parse]") {
    GlobalDataOwner globalDataOwner;
    GlobalData& globalData = globalDataOwner.globalData();
    TestMapSettings& testMapSettings = globalData.m_commandLineData.testMapSettings;
    TestMapCommandLineFlags testMapCommandLineFlags(globalData);

    SECTION("-testMap: the map, no shell map, no intro") {
        globalData.m_shellMapOn = TRUE;
        globalData.m_playIntro = TRUE;
        globalData.m_playSizzle = TRUE;
        std::vector<std::string> texts = {"-testMap", "Maps/Test/Test.map"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(testMapCommandLineFlags.parse("-testMap", arguments));

        CHECK(testMapSettings.map == "Maps/Test/Test.map");
        CHECK_FALSE(globalData.m_shellMapOn);
        CHECK_FALSE(globalData.m_playIntro);
        CHECK_FALSE(globalData.m_playSizzle);
        CHECK(arguments.consumedCount() == 2);
    }
    SECTION("-testMap without a map: nothing changes") {
        globalData.m_shellMapOn = TRUE;
        std::vector<std::string> texts = {"-testMap"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(testMapCommandLineFlags.parse("-testMap", arguments));

        CHECK(testMapSettings.map.isEmpty());
        CHECK(globalData.m_shellMapOn);
        CHECK(arguments.consumedCount() == 1);
    }
    SECTION("a flag of a text: the argument as it is") {
        const auto [flag, setting] = GENERATE(table<std::string, AsciiString TestMapSettings::*>({
            {"-testMapFaction", &TestMapSettings::faction},
            {"-testMapAIDifficulty", &TestMapSettings::aiDifficulty},
            {"-testMapObject", &TestMapSettings::reportObject},
            {"-testMapLoadFile", &TestMapSettings::loadFile},
            {"-testMapCells", &TestMapSettings::cells},
            {"-testMapListObjects", &TestMapSettings::listObjects},
            {"-testMapRallyPoint", &TestMapSettings::rallyPoint},
            {"-testMapBuild", &TestMapSettings::build},
            {"-testMapLookAt", &TestMapSettings::lookAt},
            {"-testMapCameraAt", &TestMapSettings::cameraAt},
            {"-testMapAIFaction", &TestMapSettings::aiFactions},
            {"-testMapAIStart", &TestMapSettings::aiStarts},
            {"-testMapAITeam", &TestMapSettings::aiTeams},
            {"-testMapAttack", &TestMapSettings::attack},
            {"-testMapAttackGround", &TestMapSettings::attackGround},
            {"-testMapShots", &TestMapSettings::shots},
            {"-testMapProjectiles", &TestMapSettings::projectiles},
            {"-testMapFirstMap", &TestMapSettings::firstMap},
            {"-testMapAnimations", &TestMapSettings::animations},
            {"-testMapAudioEvents", &TestMapSettings::audioEvents},
            {"-testMapThen", &TestMapSettings::thenMap},
            {"-testMapSelect", &TestMapSettings::select},
            {"-testMapMove", &TestMapSettings::move},
            {"-testMapAgentCounters", &TestMapSettings::agentCounters},
            {"-testMapKill", &TestMapSettings::kill},
            {"-testMapTeam", &TestMapSettings::team},
            {"-testMapFollow", &TestMapSettings::follow},
            {"-testMapCrcLog", &TestMapSettings::crcLog},
        }));
        std::vector<std::string> texts = {flag, "a,1;b,2"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(testMapCommandLineFlags.parse(flag, arguments));

        CHECK(testMapSettings.*setting == "a,1;b,2");
        CHECK(arguments.consumedCount() == 2);
    }
    SECTION("a flag of a number: the number") {
        const auto [flag, setting] = GENERATE(table<std::string, Int TestMapSettings::*>({
            {"-testMapAI", &TestMapSettings::aiCount},
            {"-testMapStart", &TestMapSettings::startPosition},
            {"-testMapColor", &TestMapSettings::color},
            {"-testMapFrames", &TestMapSettings::frames},
            {"-testMapSeed", &TestMapSettings::seed},
            {"-testMapSaveFrame", &TestMapSettings::saveFrame},
            {"-testMapTrackObjects", &TestMapSettings::trackObjectsFrames},
            {"-testMapAgent", &TestMapSettings::agentFrames},
            {"-testMapCrcTrace", &TestMapSettings::crcTraceFrame},
        }));
        std::vector<std::string> texts = {flag, "42"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(testMapCommandLineFlags.parse(flag, arguments));

        CHECK(testMapSettings.*setting == 42);
        CHECK(arguments.consumedCount() == 2);
        CHECK(arguments.errors().empty());
    }
    SECTION("a flag of a number with no number: the setting unchanged, an error") {
        testMapSettings.frames = 300;
        std::vector<std::string> texts = {"-testMapFrames", "many"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(testMapCommandLineFlags.parse("-testMapFrames", arguments));

        CHECK(testMapSettings.frames == 300);
        CHECK(arguments.consumedCount() == 2);
        CHECK(arguments.errors() == std::vector<std::string>{"-testMapFrames 'many' is not a number"});
    }
    SECTION("a switch: on, no argument read") {
        const auto [flag, setting] = GENERATE(table<std::string, Bool TestMapSettings::*>({
            {"-testMapRoads", &TestMapSettings::roads},
            {"-testMapCamera", &TestMapSettings::camera},
            {"-testMapRealTime", &TestMapSettings::realTime},
            {"-testMapMusicScripts", &TestMapSettings::musicScripts},
            {"-testMapAudioLog", &TestMapSettings::audioLog},
            {"-testMapFloatingTextLog", &TestMapSettings::floatingTextLog},
            {"-testMapResult", &TestMapSettings::result},
            {"-testMapDeathLog", &TestMapSettings::deathLog},
        }));
        std::vector<std::string> texts = {flag, "next"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(testMapCommandLineFlags.parse(flag, arguments));

        CHECK(testMapSettings.*setting);
        CHECK(arguments.consumedCount() == 1);
    }
    SECTION("the flag's case aside") {
        std::vector<std::string> texts = {"-TESTMAPSEED", "7"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(testMapCommandLineFlags.parse("-TESTMAPSEED", arguments));

        CHECK(testMapSettings.seed == 7);
    }
    SECTION("a flag that is no -testMap flag: false, nothing read") {
        std::vector<std::string> texts = {"-testMapUnknown", "7"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK_FALSE(testMapCommandLineFlags.parse("-testMapUnknown", arguments));

        CHECK(arguments.consumedCount() == 1);
    }
}
