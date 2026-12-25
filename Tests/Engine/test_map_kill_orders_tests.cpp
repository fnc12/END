// TestMapKillOrders (Common/TestMapKillOrders.h): -testMapKill. A kill of this frame looks the object up in the logic's
// objects: covered by the headless -testMap scripts (scripts/qa/maps/) until the logic is injected.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Common/TestMapKillOrders.h"
#include "Common/TestMapListParser.h"
#include "GameLogic/Damage.h"
#include "StandardErrorCapture.h"

#include <string_view>

TEST_CASE("TestMapKillOrders", "[send]") {
    const TestMapListParser testMapListParser;
    StandardErrorCapture standardErrorCapture;

    SECTION("orders of other frames or of the wrong number of fields: nothing") {
        const TestMapKillOrders testMapKillOrders("Tank,EXPLODED,51;Tank,50;Tank,EXPLODED,50,more", testMapListParser);

        testMapKillOrders.send(50);

        CHECK(standardErrorCapture.text().empty());
    }
}

TEST_CASE("TestMapKillOrders", "[deathTypeOf]") {
    const TestMapListParser testMapListParser;
    const TestMapKillOrders testMapKillOrders("", testMapListParser);
    const auto [deathName, expectedDeathType] = GENERATE(table<std::string_view, Int>({
        {"NORMAL", DEATH_NORMAL},
        {"EXPLODED", DEATH_EXPLODED},
        {"SWALLOWED", DEATH_SWALLOWED},
        {"exploded", DEATH_NUM_TYPES},
        {"NOPE", DEATH_NUM_TYPES},
        {"", DEATH_NUM_TYPES},
    }));

    CHECK(testMapKillOrders.deathTypeOf(deathName) == expectedDeathType);
}
