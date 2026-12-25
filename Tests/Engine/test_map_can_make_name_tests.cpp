// TestMapCanMakeName (Common/TestMapCanMakeName.h): BuildAssistant::canMakeUnit's answer in the TEST_MAP lines' words.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Common/TestMapCanMakeName.h"

#include <string>
#include <utility>

TEST_CASE("TestMapCanMakeName", "[nameOf]") {
    const TestMapCanMakeName testMapCanMakeName;
    const auto [canMakeType, expectedName] = GENERATE(table<CanMakeType, std::string>({
        {CANMAKE_OK, "ok"},
        {CANMAKE_NO_PREREQ, "no_prereq"},
        {CANMAKE_NO_MONEY, "no_money"},
        {CANMAKE_FACTORY_IS_DISABLED, "factory_is_disabled"},
        {CANMAKE_QUEUE_FULL, "queue_full"},
        {CANMAKE_PARKING_PLACES_FULL, "parking_places_full"},
        {CANMAKE_MAXED_OUT_FOR_PLAYER, "maxed_out_for_player"},
        {static_cast<CanMakeType>(99), "unknown"},
    }));

    CHECK(std::string(testMapCanMakeName.nameOf(canMakeType)) == expectedName);
}
