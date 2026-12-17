// GeneralsX @feature fnc12 13/12/2026 -lanTestSlots items, "faction:start:team" (Common/LanTestSlotSettingParser.h):
// an empty field is not set by the host.
#include <catch2/catch_all.hpp>

#include "Common/LanTestSlotSettingParser.h"

TEST_CASE("lan test slot setting: all fields") {
    const LanTestSlotSetting setting = LanTestSlotSettingParser().parseItem("FactionAmerica:3:2");
    CHECK(setting.faction == "FactionAmerica");
    CHECK(setting.startPosition == 2);
    CHECK(setting.team == 1);
    CHECK_FALSE(setting.isObserver());
}

TEST_CASE("lan test slot setting: 0 is random or no team; missing and empty fields are not set") {
    const LanTestSlotSettingParser parser;
    const LanTestSlotSetting random = parser.parseItem("Random:0:0");
    CHECK(random.startPosition == -1);
    CHECK(random.team == -1);
    const LanTestSlotSetting factionOnly = parser.parseItem("FactionChina");
    CHECK(factionOnly.faction == "FactionChina");
    CHECK_FALSE(factionOnly.startPosition.has_value());
    CHECK_FALSE(factionOnly.team.has_value());
    const LanTestSlotSetting teamOnly = parser.parseItem("::1");
    CHECK_FALSE(teamOnly.faction.has_value());
    CHECK_FALSE(teamOnly.startPosition.has_value());
    CHECK(teamOnly.team == 0);
    const LanTestSlotSetting nothing = parser.parseItem("");
    CHECK_FALSE(nothing.faction.has_value());
    CHECK_FALSE(nothing.team.has_value());
}

TEST_CASE("lan test slot setting: observers, any case") {
    const LanTestSlotSettingParser parser;
    CHECK(parser.parseItem("Observer").isObserver());
    CHECK(parser.parseItem("observer").isObserver());
    CHECK_FALSE(parser.parseItem("Observers").isObserver());
    CHECK_FALSE(parser.parseItem("::1").isObserver());
}

TEST_CASE("lan test slot setting: a list keeps empty items in place") {
    const std::vector<LanTestSlotSetting> settings = LanTestSlotSettingParser().parseList("Observer;;Random:0:2");
    REQUIRE(settings.size() == 3);
    CHECK(settings.at(0).isObserver());
    CHECK_FALSE(settings.at(1).faction.has_value());
    CHECK(settings.at(2).team == 1);
}

TEST_CASE("lan test slot setting: the seats of a hosted room leave the observers out") {
    const LanTestSlotSettingParser parser;
    // The observer test of run-lan-tests-linux.sh: three humans (the second observes) and an easy computer.
    const std::vector<BotRoomSeat> seats =
        parser.seats(3, "easy", "FactionAmerica:1;Observer;FactionChina:3;FactionGLA:2");
    REQUIRE(seats.size() == 3);
    CHECK(seats.at(0).kind == BotRoomSeat::Kind::person);
    CHECK(seats.at(1).kind == BotRoomSeat::Kind::person);
    CHECK(seats.at(2).kind == BotRoomSeat::Kind::computer);
    CHECK(seats.at(2).difficulty == "easy");
    CHECK(parser.seats(2, "", "").size() == 2);
}
