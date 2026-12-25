// Map objects owned by a start position and marked with objectForSide: which players they are created for
// (Core/GameEngine/Include/Common/StartPositionSideRule.h).
#include <catch2/catch_all.hpp>

#include "Common/StartPositionSideRule.h"

#include <string_view>

TEST_CASE("StartPositionSideRule", "[isCreatedFor]") {
    const StartPositionSideRule startPositionSideRule;
    SECTION("an object without objectForSide is created for every side") {
        const std::string_view playerSide = GENERATE(std::string_view("America"),
                                                     std::string_view("China"),
                                                     std::string_view("GLA"),
                                                     std::string_view("AmericaAirForceGeneral"),
                                                     std::string_view(""));
        INFO(playerSide);
        CHECK(startPositionSideRule.isCreatedFor("", playerSide));
    }
    SECTION("an object for a side is created for a player of that side") {
        const std::string_view side =
            GENERATE(std::string_view("America"), std::string_view("China"), std::string_view("GLA"));
        INFO(side);
        CHECK(startPositionSideRule.isCreatedFor(side, side));
    }
    SECTION("an object for a side is left out for every other side") {
        const auto [objectForSide, playerSide] = GENERATE(std::pair<std::string_view, std::string_view>{"America", "China"},
                                                          std::pair<std::string_view, std::string_view>{"America", "GLA"},
                                                          std::pair<std::string_view, std::string_view>{"China", "America"},
                                                          std::pair<std::string_view, std::string_view>{"GLA", "China"},
                                                          std::pair<std::string_view, std::string_view>{"America", "AmericaAirForceGeneral"},
                                                          std::pair<std::string_view, std::string_view>{"America", "america"},
                                                          std::pair<std::string_view, std::string_view>{"America", ""});
        INFO(objectForSide << " for " << playerSide);
        CHECK_FALSE(startPositionSideRule.isCreatedFor(objectForSide, playerSide));
    }
}
