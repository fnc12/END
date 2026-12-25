// TestMapGameStarter (Common/TestMapGameStarter.h): what needs no engine global. startGame and factionIndex need the
// map cache, the player templates and the game info: covered by the headless -testMap scripts (scripts/qa/maps/) until
// those singletons are injected.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Common/TestMapAIDifficulties.h"
#include "Common/TestMapGameStarter.h"
#include "Common/TestMapListParser.h"

TEST_CASE("TestMapGameStarter", "[findMap]") {
    const TestMapListParser testMapListParser;
    const TestMapAIDifficulties testMapAIDifficulties("", testMapListParser);
    const TestMapGameStarter testMapGameStarter(testMapListParser, testMapAIDifficulties);

    SECTION("no map cache: no map") {
        CHECK(testMapGameStarter.findMap("Tournament Desert") == nullptr);
    }
}

TEST_CASE("TestMapGameStarter", "[withSeparator]") {
    const TestMapListParser testMapListParser;
    const TestMapAIDifficulties testMapAIDifficulties("", testMapListParser);
    const TestMapGameStarter testMapGameStarter(testMapListParser, testMapAIDifficulties);

    SECTION("both separators become the one asked for") {
        CHECK(testMapGameStarter.withSeparator("Maps\\Test/Test.map", '/') == "Maps/Test/Test.map");
        CHECK(testMapGameStarter.withSeparator("Maps\\Test/Test.map", '\\') == "Maps\\Test\\Test.map");
    }
    SECTION("no separator: the same path") {
        CHECK(testMapGameStarter.withSeparator("Test", '/') == "Test");
    }
}

TEST_CASE("TestMapGameStarter", "[aiSlotState]") {
    const TestMapListParser testMapListParser;
    const TestMapAIDifficulties testMapAIDifficulties("", testMapListParser);
    const TestMapGameStarter testMapGameStarter(testMapListParser, testMapAIDifficulties);
    const auto [difficulty, expectedSlotState] = GENERATE(table<Int, SlotState>({
        {0, SLOT_EASY_AI},
        {1, SLOT_MED_AI},
        {2, SLOT_BRUTAL_AI},
        {-1, SLOT_MED_AI},
        {7, SLOT_MED_AI},
    }));

    CHECK(testMapGameStarter.aiSlotState(difficulty) == expectedSlotState);
}

TEST_CASE("TestMapGameStarter", "[teamNumberOf]") {
    const TestMapListParser testMapListParser;
    const TestMapAIDifficulties testMapAIDifficulties("", testMapListParser);
    const TestMapGameStarter testMapGameStarter(testMapListParser, testMapAIDifficulties);

    SECTION("a team the lobby offers: its slot team number") {
        const auto [team, expectedTeamNumber] = GENERATE(table<Int, Int>({
            {1, 0},
            {2, 1},
            {4, 3},
        }));

        CHECK(testMapGameStarter.teamNumberOf(team) == expectedTeamNumber);
    }
    SECTION("no team or one the game does not have: no team") {
        const Int team = GENERATE(0, -1, 5, 9);

        CHECK(testMapGameStarter.teamNumberOf(team) == -1);
    }
}
