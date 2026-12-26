// TestMapImpl (Common/TestMapImpl.h) is an object made from its settings: what it does before its map is started needs none
// of the engine's globals, which stay null here. Starting a map (start, runHeadless, the requested branch of
// startQueued) and the orders of a started game need the engine (the map cache, the logic, the client): those are
// covered by the headless -testMapImpl scripts (scripts/qa/maps/) until those singletons are injected.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/TestMapImpl.h"
#include "Common/TestMapSettings.h"
#include "StandardErrorCapture.h"

namespace {
    TestMapSettings testMapSettingsOfMap(const char* map) {
        TestMapSettings testMapSettings;
        testMapSettings.map = map;
        return testMapSettings;
    }
}

TEST_CASE("TestMapSettings", "[constructor]") {
    const TestMapSettings testMapSettings;

    CHECK(testMapSettings.map.isEmpty());
    CHECK(testMapSettings.faction == "FactionAmerica");
    CHECK(testMapSettings.aiCount == 1);
    CHECK(testMapSettings.aiDifficulty.isEmpty());
    CHECK(testMapSettings.startPosition == 1);
    CHECK(testMapSettings.color == -1);
    CHECK(testMapSettings.frames == 300);
    CHECK(testMapSettings.seed == 0);
    CHECK(testMapSettings.saveFrame == 0);
    CHECK(testMapSettings.roads == FALSE);
    CHECK(testMapSettings.realTime == FALSE);
    CHECK(testMapSettings.crcTraceFrame == 0);
    CHECK(testMapSettings.trackObjectsFrames == 0);
    CHECK(testMapSettings.musicScripts == FALSE);
    CHECK(testMapSettings.audioLog == FALSE);
    CHECK(testMapSettings.agentFrames == 0);
    CHECK(testMapSettings.team.isEmpty());
    CHECK(testMapSettings.result == FALSE);
    CHECK(testMapSettings.deathLog == FALSE);
    CHECK(testMapSettings.aiTeams.isEmpty());
}

TEST_CASE("TestMapImpl", "[constructor]") {
    TestMapSettings testMapSettings = testMapSettingsOfMap("Maps\\Test\\Test.map");

    const TestMapImpl testMapImpl(testMapSettings);
    // The test map keeps a copy: the command line's settings may change (or go) after it is made.
    testMapSettings.map.clear();

    CHECK(testMapImpl.isRequested());
    CHECK_FALSE(testMapImpl.isTestPlay());
}

TEST_CASE("TestMapImpl", "[isRequested]") {
    SECTION("no map") {
        const TestMapImpl testMapImpl(TestMapSettings{});

        CHECK_FALSE(testMapImpl.isRequested());
    }
    SECTION("a map") {
        const TestMapImpl testMapImpl(testMapSettingsOfMap("Test"));

        CHECK(testMapImpl.isRequested());
    }
}

TEST_CASE("TestMapImpl", "[isTestPlay]") {
    // Only start() makes a test play (it needs the engine): a test map that was not started is none.
    const TestMapImpl testMapImpl(testMapSettingsOfMap("Test"));

    CHECK_FALSE(testMapImpl.isTestPlay());
}

TEST_CASE("TestMapImpl", "[startQueued]") {
    SECTION("no map: nothing is started") {
        TestMapImpl testMapImpl(TestMapSettings{});

        testMapImpl.startQueued();

        CHECK_FALSE(testMapImpl.isRequested());
        CHECK_FALSE(testMapImpl.isTestPlay());
    }
}

TEST_CASE("TestMapImpl", "[updateOrders]") {
    SECTION("not a test play: no orders, the engine is not asked") {
        TestMapSettings testMapSettings = testMapSettingsOfMap("Test");
        testMapSettings.kill = "Unit,NORMAL,1";
        testMapSettings.build = "Factory,Button,1";
        TestMapImpl testMapImpl(testMapSettings);

        testMapImpl.updateOrders();

        CHECK(testMapImpl.isRequested());
        CHECK_FALSE(testMapImpl.isTestPlay());
    }
}

TEST_CASE("TestMapImpl", "[noteStartingCamera]") {
    SECTION("not a test play: no line") {
        TestMapSettings testMapSettings = testMapSettingsOfMap("Test");
        testMapSettings.result = TRUE;
        TestMapImpl testMapImpl(testMapSettings);
        StandardErrorCapture standardErrorCapture;

        testMapImpl.noteStartingCamera("Player_2_Start");

        CHECK(standardErrorCapture.text().empty());
    }
}

TEST_CASE("TestMapImpl", "[noteObjectContents]") {
    SECTION("counted for the result line only: no line of its own") {
        TestMapImpl testMapImpl(testMapSettingsOfMap("Test"));
        StandardErrorCapture standardErrorCapture;

        testMapImpl.noteObjectContents(3);

        CHECK(standardErrorCapture.text().empty());
    }
}

TEST_CASE("TestMapImpl", "[noteObjectContentsRefused]") {
    SECTION("not a test play: no line (the container is not read)") {
        TestMapImpl testMapImpl(testMapSettingsOfMap("Test"));
        StandardErrorCapture standardErrorCapture;
        const Object& containerObject = *reinterpret_cast<const Object*>(0x1000);

        testMapImpl.noteObjectContentsRefused(containerObject, "no template NoSuchUnit");

        CHECK(standardErrorCapture.text().empty());
    }
}
