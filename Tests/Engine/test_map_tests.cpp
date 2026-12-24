// TestMap (Common/TestMap.h) is an object made from its settings: what it does before its map is started needs none
// of the engine's globals, which stay null here. Starting a map (start, runHeadless, the requested branch of
// startQueued) and the orders of a started game need the engine (the map cache, the logic, the client): those are
// covered by the headless -testMap scripts (scripts/qa/maps/) until those singletons are injected.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/TestMap.h"
#include "Common/TestMapSettings.h"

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
    CHECK(testMapSettings.aiDifficulty == 1);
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
}

TEST_CASE("TestMap", "[constructor]") {
    TestMapSettings testMapSettings = testMapSettingsOfMap("Maps\\Test\\Test.map");

    const TestMap testMap(testMapSettings);
    // The test map keeps a copy: the command line's settings may change (or go) after it is made.
    testMapSettings.map.clear();

    CHECK(testMap.isRequested());
    CHECK_FALSE(testMap.isTestPlay());
}

TEST_CASE("TestMap", "[isRequested]") {
    SECTION("no map") {
        const TestMap testMap(TestMapSettings{});

        CHECK_FALSE(testMap.isRequested());
    }
    SECTION("a map") {
        const TestMap testMap(testMapSettingsOfMap("Test"));

        CHECK(testMap.isRequested());
    }
}

TEST_CASE("TestMap", "[isTestPlay]") {
    // Only start() makes a test play (it needs the engine): a test map that was not started is none.
    const TestMap testMap(testMapSettingsOfMap("Test"));

    CHECK_FALSE(testMap.isTestPlay());
}

TEST_CASE("TestMap", "[startQueued]") {
    SECTION("no map: nothing is started") {
        TestMap testMap(TestMapSettings{});

        testMap.startQueued();

        CHECK_FALSE(testMap.isRequested());
        CHECK_FALSE(testMap.isTestPlay());
    }
}

TEST_CASE("TestMap", "[updateOrders]") {
    SECTION("not a test play: no orders, the engine is not asked") {
        TestMapSettings testMapSettings = testMapSettingsOfMap("Test");
        testMapSettings.kill = "Unit,NORMAL,1";
        testMapSettings.build = "Factory,Button,1";
        TestMap testMap(testMapSettings);

        testMap.updateOrders();

        CHECK(testMap.isRequested());
        CHECK_FALSE(testMap.isTestPlay());
    }
}
