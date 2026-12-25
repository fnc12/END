// TestMapGameStarter (Common/TestMapGameStarter.h): what needs no engine global. startGame and factionIndex need the
// map cache, the player templates and the game info: covered by the headless -testMap scripts (scripts/qa/maps/) until
// those singletons are injected.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Common/TestMapAIDifficulties.h"
#include "Common/TestMapGameStarter.h"
#include "Common/TestMapListParser.h"

#include <optional>
#include <string>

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
        const auto [team, expectedTeamNumber] = GENERATE(table<std::string, Int>({
            {"1", 0},
            {"2", 1},
            {"4", 3},
        }));

        CHECK(testMapGameStarter.teamNumberOf(team) == std::optional<Int>(expectedTeamNumber));
    }
    SECTION("no text or 0: no team") {
        const std::string team = GENERATE(std::string(""), std::string("0"));

        CHECK(testMapGameStarter.teamNumberOf(team) == std::optional<Int>(-1));
    }
    SECTION("a team the game does not have: none") {
        const std::string team = GENERATE(std::string("-1"), std::string("5"), std::string("9"));

        CHECK_FALSE(testMapGameStarter.teamNumberOf(team).has_value());
    }
    SECTION("not a whole decimal number: none") {
        const std::string team = GENERATE(std::string("two"),
                                          std::string("2x"),
                                          std::string(" 2"),
                                          std::string("2.0"),
                                          std::string("+2"),
                                          std::string("99999999999999999999"));

        CHECK_FALSE(testMapGameStarter.teamNumberOf(team).has_value());
    }
}
