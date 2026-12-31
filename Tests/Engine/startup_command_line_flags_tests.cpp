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

#include <catch2/catch_test_macros.hpp>

#include "GlobalDataOwner.h"

#include "Common/CommandLineArguments.h"
#include "Common/GlobalData.h"
#include "Common/StartupCommandLineFlags.h"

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

TEST_CASE("StartupCommandLineFlags", "[constructor]") {
    GlobalDataOwner globalDataOwner;
    GlobalData& globalData = globalDataOwner.globalData();
    const Bool windowedBefore = globalData.m_windowed;
    const Int jobsBefore = globalData.m_simulateReplayJobs;

    StartupCommandLineFlags startupCommandLineFlags(globalData);

    CHECK(globalData.m_windowed == windowedBefore);
    CHECK(globalData.m_simulateReplayJobs == jobsBefore);
}

TEST_CASE("StartupCommandLineFlags", "[parse]") {
    GlobalDataOwner globalDataOwner;
    GlobalData& globalData = globalDataOwner.globalData();
    StartupCommandLineFlags startupCommandLineFlags(globalData);

    SECTION("-win and -fullscreen: the window, the given GlobalData") {
        std::vector<std::string> texts = {"-win", "-fullscreen"};
        const std::vector<char*> pointers = argumentPointers(texts);
        globalData.m_windowed = false;
        CommandLineArguments winArguments(pointers, 0);

        CHECK(startupCommandLineFlags.parse("-win", winArguments));

        CHECK(globalData.m_windowed);
        CHECK(winArguments.consumedCount() == 1);

        CommandLineArguments fullscreenArguments(pointers, 1);

        CHECK(startupCommandLineFlags.parse("-fullscreen", fullscreenArguments));

        CHECK_FALSE(globalData.m_windowed);
        CHECK(fullscreenArguments.consumedCount() == 1);
    }
    SECTION("a flag's case aside, as EA's parser matched it") {
        std::vector<std::string> texts = {"-WIN"};
        const std::vector<char*> pointers = argumentPointers(texts);
        globalData.m_windowed = false;
        CommandLineArguments arguments(pointers, 0);

        CHECK(startupCommandLineFlags.parse("-WIN", arguments));

        CHECK(globalData.m_windowed);
    }
    SECTION("a flag of another phase: not known, nothing read") {
        std::vector<std::string> texts = {"-xres", "800"};
        const std::vector<char*> pointers = argumentPointers(texts);
        const Int xResolutionBefore = globalData.m_xResolution;
        CommandLineArguments arguments(pointers, 0);

        CHECK_FALSE(startupCommandLineFlags.parse("-xres", arguments));

        CHECK(globalData.m_xResolution == xResolutionBefore);
        CHECK(arguments.consumedCount() == 1);
    }
    SECTION("-headlessFullData") {
        std::vector<std::string> texts = {"-headlessFullData"};
        const std::vector<char*> pointers = argumentPointers(texts);
        globalData.m_headlessFullData = FALSE;
        CommandLineArguments arguments(pointers, 0);

        CHECK(startupCommandLineFlags.parse("-headlessFullData", arguments));

        CHECK(globalData.m_headlessFullData);
    }
    SECTION("-looseWins") {
        std::vector<std::string> texts = {"-looseWins"};
        const std::vector<char*> pointers = argumentPointers(texts);
        globalData.m_looseFilesWin = FALSE;
        CommandLineArguments arguments(pointers, 0);

        CHECK(startupCommandLineFlags.parse("-looseWins", arguments));

        CHECK(globalData.m_looseFilesWin);
    }
    SECTION("-jobs 4") {
        std::vector<std::string> texts = {"-jobs", "4"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(startupCommandLineFlags.parse("-jobs", arguments));

        CHECK(globalData.m_simulateReplayJobs == 4);
        CHECK(arguments.consumedCount() == 2);
    }
    SECTION("-assetPath and -generalsAssetPath: the folders") {
        std::vector<std::string> texts = {"-assetPath", "/games/zh", "-generalsAssetPath", "/games/generals"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments assetPathArguments(pointers, 0);

        CHECK(startupCommandLineFlags.parse("-assetPath", assetPathArguments));

        CHECK(globalData.m_assetPath == "/games/zh");
        CHECK(assetPathArguments.consumedCount() == 2);

        CommandLineArguments generalsAssetPathArguments(pointers, 2);

        CHECK(startupCommandLineFlags.parse("-generalsAssetPath", generalsAssetPathArguments));

        CHECK(globalData.m_generalsAssetPath == "/games/generals");
        CHECK(generalsAssetPathArguments.consumedCount() == 2);
    }
    SECTION("-userDataDir <folder>: only consumed") {
        std::vector<std::string> texts = {"-userDataDir", "/home/player/END"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments arguments(pointers, 0);

        CHECK(startupCommandLineFlags.parse("-userDataDir", arguments));

        CHECK(arguments.consumedCount() == 2);
    }
    SECTION("-replayTrace and its options") {
        std::vector<std::string> texts = {"-replayTrace",
                                          "trace.txt",
                                          "-replayTraceMoney",
                                          "30",
                                          "-replayTracePositions",
                                          "60",
                                          "-replayTraceTerrain",
                                          "8",
                                          "-replayTraceAll"};
        const std::vector<char*> pointers = argumentPointers(texts);
        CommandLineArguments traceArguments(pointers, 0);
        CommandLineArguments moneyArguments(pointers, 2);
        CommandLineArguments positionsArguments(pointers, 4);
        CommandLineArguments terrainArguments(pointers, 6);
        CommandLineArguments allArguments(pointers, 8);

        CHECK(startupCommandLineFlags.parse("-replayTrace", traceArguments));
        CHECK(startupCommandLineFlags.parse("-replayTraceMoney", moneyArguments));
        CHECK(startupCommandLineFlags.parse("-replayTracePositions", positionsArguments));
        CHECK(startupCommandLineFlags.parse("-replayTraceTerrain", terrainArguments));
        CHECK(startupCommandLineFlags.parse("-replayTraceAll", allArguments));

        CHECK(globalData.m_replayTraceOptions.file == "trace.txt");
        CHECK(globalData.m_replayTraceOptions.moneyFrames == 30);
        CHECK(globalData.m_replayTraceOptions.positionFrames == 60);
        CHECK(globalData.m_replayTraceOptions.terrainCellSize == 8);
        CHECK(globalData.m_replayTraceOptions.allObjects);
    }
    SECTION("-replayTraceMoney with no number: an error, the setting stays") {
        std::vector<std::string> texts = {"-replayTraceMoney", "often"};
        const std::vector<char*> pointers = argumentPointers(texts);
        const UnsignedInt moneyFramesBefore = globalData.m_replayTraceOptions.moneyFrames;
        CommandLineArguments arguments(pointers, 0);

        CHECK(startupCommandLineFlags.parse("-replayTraceMoney", arguments));

        CHECK(globalData.m_replayTraceOptions.moneyFrames == moneyFramesBefore);
        CHECK(arguments.errors().size() == 1);
    }
    SECTION("-lanNamesCheck: the check, no shell map, no intro") {
        std::vector<std::string> texts = {"-lanNamesCheck"};
        const std::vector<char*> pointers = argumentPointers(texts);
        globalData.m_shellMapOn = TRUE;
        globalData.m_playIntro = TRUE;
        globalData.m_playSizzle = TRUE;
        CommandLineArguments arguments(pointers, 0);

        CHECK(startupCommandLineFlags.parse("-lanNamesCheck", arguments));

        CHECK(globalData.m_commandLineData.lanNamesCheck);
        CHECK_FALSE(globalData.m_shellMapOn);
        CHECK_FALSE(globalData.m_playIntro);
        CHECK_FALSE(globalData.m_playSizzle);
    }
}

TEST_CASE("turnAudioOff") {
    GlobalDataOwner globalDataOwner;
    GlobalData& globalData = globalDataOwner.globalData();
    globalData.m_audioOn = true;
    globalData.m_speechOn = true;
    globalData.m_soundsOn = true;
    globalData.m_musicOn = true;

    turnAudioOff(globalData);

    CHECK_FALSE(globalData.m_audioOn);
    CHECK_FALSE(globalData.m_speechOn);
    CHECK_FALSE(globalData.m_soundsOn);
    CHECK_FALSE(globalData.m_musicOn);
}
