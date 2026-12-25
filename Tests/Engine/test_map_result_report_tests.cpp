// TestMapResultReport (Common/TestMapResultReport.h): -testMapResult. A decided game's winners come from
// TheVictoryConditions and ThePlayerList: covered by the headless -testMap scripts (scripts/qa/maps/) until they are
// injected.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/TestMapPlayerName.h"
#include "Common/TestMapResultReport.h"
#include "StandardErrorCapture.h"

#include <string>
#include <vector>

TEST_CASE("TestMapResultReport", "[isDecided]") {
    const TestMapPlayerName testMapPlayerName;
    const TestMapResultReport testMapResultReport(testMapPlayerName);

    SECTION("no victory conditions: not decided") {
        CHECK_FALSE(testMapResultReport.isDecided());
    }
}

TEST_CASE("TestMapResultReport", "[print]") {
    const TestMapPlayerName testMapPlayerName;
    const TestMapResultReport testMapResultReport(testMapPlayerName);
    StandardErrorCapture standardErrorCapture;

    SECTION("not decided: a draw at the run's last frame") {
        testMapResultReport.print(1800);

        CHECK(standardErrorCapture.text() == "TEST_MAP result draw frame=1800\n");
    }
}

TEST_CASE("TestMapResultReport", "[line]") {
    const TestMapPlayerName testMapPlayerName;
    const TestMapResultReport testMapResultReport(testMapPlayerName);

    SECTION("no winner: a draw") {
        CHECK(testMapResultReport.line({}, 108000) == "TEST_MAP result draw frame=108000\n");
    }
    SECTION("one winner") {
        const std::vector<std::string> winnerNames{"player1"};

        CHECK(testMapResultReport.line(winnerNames, 4321) == "TEST_MAP result winner=player1 frame=4321\n");
    }
    SECTION("an alliance: its players in player order") {
        const std::vector<std::string> winnerNames{"player0", "player2"};

        CHECK(testMapResultReport.line(winnerNames, 4321) == "TEST_MAP result winner=player0;player2 frame=4321\n");
    }
}
