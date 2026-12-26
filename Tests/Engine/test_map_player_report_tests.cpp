// TestMapPlayerReport (Common/TestMapPlayerReport.h): the players of a -testMap skirmish. The players themselves come
// from ThePlayerList and TheGameInfo: covered by the headless -testMap scripts (scripts/qa/maps/) until they are
// injected.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Common/GameCommon.h"
#include "Common/TestMapPlayerName.h"
#include "Common/TestMapPlayerReport.h"
#include "StandardErrorCapture.h"

#include <string>

TEST_CASE("TestMapPlayerReport", "[print]") {
    const TestMapPlayerName testMapPlayerName;
    const TestMapPlayerReport testMapPlayerReport(testMapPlayerName);
    StandardErrorCapture standardErrorCapture;

    SECTION("no player list: nothing") {
        testMapPlayerReport.print();

        CHECK(standardErrorCapture.text().empty());
    }
}

TEST_CASE("TestMapPlayerReport", "[difficultyName]") {
    const TestMapPlayerName testMapPlayerName;
    const TestMapPlayerReport testMapPlayerReport(testMapPlayerName);

    SECTION("a human: -") {
        const Int difficulty = GENERATE(DIFFICULTY_EASY, DIFFICULTY_NORMAL, DIFFICULTY_HARD);

        CHECK(std::string(testMapPlayerReport.difficultyName(FALSE, difficulty)) == "-");
    }
    SECTION("a computer: its difficulty") {
        const auto [difficulty, expectedName] = GENERATE(table<Int, std::string>({
            {DIFFICULTY_EASY, "easy"},
            {DIFFICULTY_NORMAL, "medium"},
            {DIFFICULTY_HARD, "hard"},
            {DIFFICULTY_COUNT, "-"},
            {-1, "-"},
        }));

        CHECK(std::string(testMapPlayerReport.difficultyName(TRUE, difficulty)) == expectedName);
    }
}

TEST_CASE("TestMapPlayerReport", "[aiName]") {
    const TestMapPlayerName testMapPlayerName;
    const TestMapPlayerReport testMapPlayerReport(testMapPlayerName);

    SECTION("a human: -") {
        const bool skirmishAI = GENERATE(false, true);

        CHECK(std::string(testMapPlayerReport.aiName(false, skirmishAI)) == "-");
    }
    SECTION("a computer with the skirmish AI: AISkirmishPlayer") {
        CHECK(std::string(testMapPlayerReport.aiName(true, true)) == "AISkirmishPlayer");
    }
    SECTION("a computer without it: AIPlayer") {
        CHECK(std::string(testMapPlayerReport.aiName(true, false)) == "AIPlayer");
    }
}

TEST_CASE("TestMapPlayerReport", "[teamName]") {
    const TestMapPlayerName testMapPlayerName;
    const TestMapPlayerReport testMapPlayerReport(testMapPlayerName);

    SECTION("no team: -") {
        const Int teamNumber = GENERATE(-1, -5);

        CHECK(testMapPlayerReport.teamName(teamNumber) == "-");
    }
    SECTION("a team: its number as the lobby shows it") {
        const auto [teamNumber, expectedName] = GENERATE(table<Int, std::string>({
            {0, "1"},
            {1, "2"},
            {3, "4"},
        }));

        CHECK(testMapPlayerReport.teamName(teamNumber) == expectedName);
    }
}

TEST_CASE("TestMapPlayerReport", "[startPositionName]") {
    const TestMapPlayerName testMapPlayerName;
    const TestMapPlayerReport testMapPlayerReport(testMapPlayerName);

    SECTION("no start position: -") {
        const Int startPosition = GENERATE(-1, -5);

        CHECK(testMapPlayerReport.startPositionName(startPosition) == "-");
    }
    SECTION("a start position: its number as the lobby shows it") {
        const auto [startPosition, expectedName] = GENERATE(table<Int, std::string>({
            {0, "1"},
            {1, "2"},
            {7, "8"},
        }));

        CHECK(testMapPlayerReport.startPositionName(startPosition) == expectedName);
    }
}
