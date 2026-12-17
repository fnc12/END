// GeneralsX @feature fnc12 13/12/2026 The END bot pool's rooms, -botRoom <mode>-<difficulty>
// (Common/BotRoomConfiguration.h).
#include <catch2/catch_all.hpp>

#include "Common/BotRoomConfiguration.h"
#include "Common/BotRoomName.h"
#include "Common/LanTestSlotSettingParser.h"

TEST_CASE("bot room configuration: the names it takes") {
    BotRoomConfiguration configuration;
    for (const char* name: {"1v1-easy",
                            "1v1-medium",
                            "1v1-hard",
                            "2v2-easy",
                            "2v2-medium",
                            "2v2-hard",
                            "ffa-easy",
                            "ffa-medium",
                            "ffa-hard"}) {
        REQUIRE(configuration.parse(name));
        CHECK(configuration.name() == name);
    }
    CHECK(configuration.parse("FFA-Hard"));
    CHECK(configuration.name() == "ffa-hard");
    for (const char* name: {"", "1v1", "hard", "1v1-brutal", "3v3-hard", "1v1-", "-hard", "1v1hard"}) {
        CHECK_FALSE(configuration.parse(name));
    }
}

TEST_CASE("bot room configuration: 1v1, the person against one computer; the host observes") {
    BotRoomConfiguration configuration;
    REQUIRE(configuration.parse("1v1-medium"));
    CHECK(configuration.humans() == 2);
    CHECK(configuration.computerPlayers() == "medium");
    CHECK(configuration.slots() == "Observer");
}

TEST_CASE("bot room configuration: 2v2, the person and an ally against two computers") {
    BotRoomConfiguration configuration;
    REQUIRE(configuration.parse("2v2-hard"));
    CHECK(configuration.computerPlayers() == "hard;hard;hard");
    const LanTestSlotSettingParser parser;
    const std::vector<LanTestSlotSetting> slots = parser.parseList(configuration.slots());
    REQUIRE(slots.size() == 5);
    CHECK(slots.at(0).isObserver());
    // The person (slot 1, the first open one) on team 1, the army and the start left to the person.
    CHECK_FALSE(slots.at(1).faction.has_value());
    CHECK_FALSE(slots.at(1).startPosition.has_value());
    CHECK(slots.at(1).team == 0);
    CHECK(slots.at(2).team == 0);
    CHECK(slots.at(3).team == 1);
    CHECK(slots.at(4).team == 1);
    CHECK(BotRoomName().mode(
              parser.seats(configuration.humans(), configuration.computerPlayers(), configuration.slots())) == "2v2");
}

TEST_CASE("bot room configuration: FFA, the person against three computers") {
    BotRoomConfiguration configuration;
    REQUIRE(configuration.parse("ffa-easy"));
    CHECK(configuration.computerPlayers() == "easy;easy;easy");
    CHECK(configuration.slots() == "Observer");
    const LanTestSlotSettingParser parser;
    CHECK(BotRoomName().mode(
              parser.seats(configuration.humans(), configuration.computerPlayers(), configuration.slots())) == "FFA");
}
