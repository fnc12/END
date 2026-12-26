// TestMapGameStarter (Common/TestMapGameStarter.h): what needs no engine global. startGame and factionIndex of a
// playable faction need the map cache, the player templates and the game info: covered by the headless -testMap
// scripts (scripts/qa/maps/) until those singletons are injected.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Common/TestMapAIDifficulties.h"
#include "Common/TestMapGameStarter.h"
#include "Common/TestMapListParser.h"
#include "GameNetwork/LobbySlotRules.h"
#include "end_map/map_slot_row.h"
#include "end_map/slot_rule_values.h"

#include "PlayerTemplateIndexesMock.h"
#include "StandardErrorCapture.h"

#include <optional>
#include <string>
#include <vector>

namespace {
    // Three slots: a human without a start position, then two computers at any of the map's.
    std::vector<end_map::MapSlotRow> threeSlotsWithoutHumanStart() {
        std::vector<end_map::MapSlotRow> mapSlots(3);
        for (std::size_t position = 0; position < mapSlots.size(); ++position) {
            mapSlots.at(position).position = static_cast<std::int64_t>(position);
            mapSlots.at(position).controller = std::string(end_map::SlotRuleValues::computerController);
        }
        mapSlots.at(0).controller = std::string(end_map::SlotRuleValues::humanController);
        mapSlots.at(0).startPositions = std::string(end_map::SlotRuleValues::noStartPosition);
        return mapSlots;
    }
}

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

TEST_CASE("TestMapGameStarter", "[teamNumberOrNoTeam]") {
    const TestMapListParser testMapListParser;
    const TestMapAIDifficulties testMapAIDifficulties("", testMapListParser);
    const TestMapGameStarter testMapGameStarter(testMapListParser, testMapAIDifficulties);
    StandardErrorCapture standardErrorCapture;

    SECTION("a team teamNumberOf takes: its team number, no line") {
        CHECK(testMapGameStarter.teamNumberOrNoTeam("2") == 1);
        CHECK(testMapGameStarter.teamNumberOrNoTeam("") == -1);
        CHECK(standardErrorCapture.text().empty());
    }
    SECTION("a text teamNumberOf refuses: no team, with the line") {
        CHECK(testMapGameStarter.teamNumberOrNoTeam("7") == -1);
        CHECK(standardErrorCapture.text() == "TEST_MAP unknown team 7, using no team (teams 1 to 4)\n");
    }
}

TEST_CASE("TestMapGameStarter", "[maximumAICount]") {
    const TestMapListParser testMapListParser;
    const TestMapAIDifficulties testMapAIDifficulties("", testMapListParser);
    const TestMapGameStarter testMapGameStarter(testMapListParser, testMapAIDifficulties);

    SECTION("a map without slot rules: its start positions - 1, at most the lobby's slots - 1") {
        const auto [startPositions, expectedCount] = GENERATE(table<Int, Int>({
            {2, 1},
            {4, 3},
            {8, 7},
            {12, 7},
        }));

        CHECK(testMapGameStarter.maximumAICount(startPositions, {}, false) == expectedCount);
    }
    SECTION("a map without slot rules and an observing local player: every start position, at most the lobby's slots "
            "- 1") {
        const auto [startPositions, expectedCount] = GENERATE(table<Int, Int>({
            {2, 2},
            {4, 4},
            {7, 7},
            {8, 7},
        }));

        CHECK(testMapGameStarter.maximumAICount(startPositions, {}, true) == expectedCount);
    }
    SECTION("a map with slot rules: its slots - 1, also beyond its start positions, also for an observer") {
        const std::vector<end_map::MapSlotRow> mapSlots = threeSlotsWithoutHumanStart();
        const bool localObserves = GENERATE(false, true);

        CHECK(testMapGameStarter.maximumAICount(2, mapSlots, localObserves) == 2);
    }
}

TEST_CASE("TestMapGameStarter", "[slotStartPosition]") {
    const TestMapListParser testMapListParser;
    const TestMapAIDifficulties testMapAIDifficulties("", testMapListParser);
    const TestMapGameStarter testMapGameStarter(testMapListParser, testMapAIDifficulties);
    const PlayerTemplateIndexesMock playerTemplateIndexesMock;

    SECTION("a map without slot rules: the position from 0, random for 0 and a position the map does not have") {
        const LobbySlotRules noRules({}, playerTemplateIndexesMock);
        const auto [startPosition, expectedStartPosition] = GENERATE(table<Int, Int>({
            {1, 0},
            {2, 1},
            {0, -1},
            {3, -1},
            {-4, -1},
        }));

        CHECK(testMapGameStarter.slotStartPosition(0, startPosition, 2, noRules) == expectedStartPosition);
    }
    SECTION("a slot whose rules give it no start position: none, whatever is asked") {
        const std::vector<end_map::MapSlotRow> mapSlots = threeSlotsWithoutHumanStart();
        const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);
        const Int startPosition = GENERATE(0, 1, 2);

        CHECK(testMapGameStarter.slotStartPosition(0, startPosition, 2, lobbySlotRules) == -1);
    }
    SECTION("a slot whose rules give it one: as without rules") {
        const std::vector<end_map::MapSlotRow> mapSlots = threeSlotsWithoutHumanStart();
        const LobbySlotRules lobbySlotRules(mapSlots, playerTemplateIndexesMock);

        CHECK(testMapGameStarter.slotStartPosition(2, 2, 2, lobbySlotRules) == 1);
        CHECK(testMapGameStarter.slotStartPosition(1, 0, 2, lobbySlotRules) == -1);
    }
    REQUIRE(playerTemplateIndexesMock.calls.empty());
}

TEST_CASE("TestMapGameStarter", "[observes]") {
    const TestMapListParser testMapListParser;
    const TestMapAIDifficulties testMapAIDifficulties("", testMapListParser);
    const TestMapGameStarter testMapGameStarter(testMapListParser, testMapAIDifficulties);

    SECTION("observer in any case: observes") {
        const std::string faction = GENERATE(std::string("observer"), std::string("Observer"), std::string("OBSERVER"));

        CHECK(testMapGameStarter.observes(faction.c_str()));
    }
    SECTION("a faction, Random or nothing: plays") {
        const std::string faction = GENERATE(std::string("FactionAmerica"),
                                             std::string("FactionObserver"),
                                             std::string("Random"),
                                             std::string(""),
                                             std::string("observers"));

        CHECK_FALSE(testMapGameStarter.observes(faction.c_str()));
    }
}

TEST_CASE("TestMapGameStarter", "[factionIndex]") {
    const TestMapListParser testMapListParser;
    const TestMapAIDifficulties testMapAIDifficulties("", testMapListParser);
    const TestMapGameStarter testMapGameStarter(testMapListParser, testMapAIDifficulties);

    SECTION("observer: the lobby's observer slot, no player template looked up") {
        CHECK(testMapGameStarter.factionIndex("observer") == PLAYERTEMPLATE_OBSERVER);
    }
    SECTION("Random or nothing: random, no player template looked up") {
        const std::string faction = GENERATE(std::string("Random"), std::string(""));

        CHECK(testMapGameStarter.factionIndex(faction.c_str()) == PLAYERTEMPLATE_RANDOM);
    }
}
