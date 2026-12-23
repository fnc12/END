// The health bar's colour as a player names it (Common/HealthBarBand.h).
#include <catch2/catch_all.hpp>

#include "Common/HealthBarBand.h"

TEST_CASE("HealthBarBand", "[nameFor]") {
    const HealthBarBand healthBarBand;
    SECTION("above two thirds: green") {
        const float ratio = GENERATE(1.0f, 0.9f, 0.67f);
        REQUIRE(healthBarBand.nameFor(ratio) == "green");
    }
    SECTION("below one third: red") {
        const float ratio = GENERATE(0.0f, 0.1f, 0.33f);
        REQUIRE(healthBarBand.nameFor(ratio) == "red");
    }
    SECTION("between: yellow") {
        const float ratio = GENERATE(0.34f, 0.5f, 0.66f);
        REQUIRE(healthBarBand.nameFor(ratio) == "yellow");
    }
}
