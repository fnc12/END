// TestMapPlayerName (Common/TestMapPlayerName.h): a player's name in the -testMap lines. A player's own name comes
// from the name keys (TheNameKeyGenerator): covered by the headless -testMap scripts (scripts/qa/maps/) until they
// are injected.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/TestMapPlayerName.h"

TEST_CASE("TestMapPlayerName", "[of]") {
    const TestMapPlayerName testMapPlayerName;

    SECTION("no player: -") {
        CHECK(testMapPlayerName.of(nullptr) == "-");
    }
}
