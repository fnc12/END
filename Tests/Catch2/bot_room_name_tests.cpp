// GeneralsX @feature fnc12 12/12/2026 The END bot host's lobby name (Common/BotRoomName.h).
// GeneralsX @feature fnc12 13/12/2026 The room's title "[BOT] vs Hard AI · 1v1 · Straight to Hormuz" from its seats, and
// the host's short player name.
#include <catch2/catch_all.hpp>

#include "Common/BotRoomName.h"
#include "Common/LanTestSlotSettingParser.h"

namespace {
    BotRoomSeat person(int team = -1) {
        BotRoomSeat seat;
        seat.team = team;
        return seat;
    }

    BotRoomSeat openSlot() {
        BotRoomSeat seat;
        seat.kind = BotRoomSeat::Kind::openSlot;
        return seat;
    }

    BotRoomSeat computer(const char* difficulty, int team = -1) {
        BotRoomSeat seat;
        seat.kind = BotRoomSeat::Kind::computer;
        seat.difficulty = difficulty;
        seat.team = team;
        return seat;
    }
}  // namespace

TEST_CASE("bot room name: the title names the opponents, the mode and the map") {
    const BotRoomName botRoomName;
    CHECK(botRoomName.title({person(), computer("hard")}, "Straight to Hormuz") ==
          "[BOT] vs Hard AI \xC2\xB7 1v1 \xC2\xB7 Straight to Hormuz");
    CHECK(botRoomName.title({person(0), computer("medium", 0), computer("medium", 1), computer("medium", 1)},
                            "Straight to Hormuz (4)") == "[BOT] vs Medium AI \xC2\xB7 2v2 \xC2\xB7 Straight to Hormuz");
    CHECK(botRoomName.title({person(), computer("easy"), computer("easy"), computer("easy")}, "Straight to Hormuz") ==
          "[BOT] vs Easy AI \xC2\xB7 FFA \xC2\xB7 Straight to Hormuz");
    // No computers, no map name.
    CHECK(botRoomName.title({person(), person()}, "") == "[BOT] 1v1");
}

TEST_CASE("bot room name: the mode from the teams") {
    const BotRoomName botRoomName;
    CHECK(botRoomName.mode({person(), computer("hard")}) == "1v1");
    CHECK(botRoomName.mode({person(), computer("hard"), computer("hard")}) == "FFA");
    CHECK(botRoomName.mode({person(1), computer("hard", 1), computer("hard", 2), computer("hard", 2)}) == "2v2");
    CHECK(botRoomName.mode({person(1), computer("hard", 1), computer("hard")}) == "2v1");
    // Every seat on a team of its own is a free for all too.
    CHECK(botRoomName.mode({person(0), computer("hard", 1), computer("hard", 2)}) == "FFA");
}

TEST_CASE("bot room name: an open slot nobody took yet joins the smallest team") {
    // The lobby sees the room before the person joined: the 2v2 room's open slot has no team yet.
    const BotRoomName botRoomName;
    CHECK(botRoomName.mode({openSlot(), computer("hard", 1), computer("hard", 2), computer("hard", 2)}) == "2v2");
    CHECK(botRoomName.mode({openSlot(), computer("hard")}) == "1v1");
    CHECK(botRoomName.mode({openSlot(), computer("hard"), computer("hard"), computer("hard")}) == "FFA");
    CHECK(botRoomName.title({openSlot(), computer("easy", 1), computer("easy", 2), computer("easy", 2)},
                            "Straight to Hormuz") == "[BOT] vs Easy AI \xC2\xB7 2v2 \xC2\xB7 Straight to Hormuz");
}

TEST_CASE("bot room name: the computers' difficulties, easiest first") {
    const BotRoomName botRoomName;
    CHECK(botRoomName.computers({person(), computer("hard"), computer("easy"), computer("hard")}) == "Easy/Hard AI");
    CHECK(botRoomName.computers({person(), person()}).empty());
}

TEST_CASE("bot room name: the host's own name fits the lobby's player name") {
    const BotRoomName botRoomName;
    CHECK(botRoomName.hostName({person(), computer("hard")}, 20) == "[BOT] 1v1 Hard AI");
    CHECK(botRoomName.hostName({person(), computer("medium"), computer("medium"), computer("medium")}, 20) ==
          "[BOT] FFA Medium AI");
    for (const char* difficulty: {"easy", "medium", "hard"}) {
        CHECK(botRoomName.characterCount(botRoomName.hostName(
                  {person(0), computer(difficulty, 0), computer(difficulty, 1), computer(difficulty, 1)},
                  20)) <= 20);
    }
    CHECK(botRoomName.characterCount(
              botRoomName.hostName({person(), computer("easy"), computer("medium"), computer("hard")}, 20)) == 20);
}

TEST_CASE("bot room name: the map list's player count after the name is dropped") {
    const BotRoomName botRoomName;
    CHECK(botRoomName.mapTitle("Straight to Hormuz (4)") == "Straight to Hormuz");
    CHECK(botRoomName.mapTitle("Tournament Desert") == "Tournament Desert");
    // A name that is only a number in brackets stays.
    CHECK(botRoomName.mapTitle("(2)") == "(2)");
    CHECK(botRoomName.isPlayerCount("(8)"));
    CHECK(botRoomName.isPlayerCount("(12)"));
    CHECK_FALSE(botRoomName.isPlayerCount("()"));
    CHECK_FALSE(botRoomName.isPlayerCount("(x)"));
    CHECK_FALSE(botRoomName.isPlayerCount("Desert"));
}

TEST_CASE("bot room name: characters, not bytes (Cyrillic map names)") {
    const BotRoomName botRoomName;
    // "Пролив Ормуз": 12 characters, 23 bytes.
    CHECK(botRoomName.characterCount("Пролив Ормуз") == 12);
    CHECK(botRoomName.firstCharacters("Ормуз", 2) == "Ор");
    CHECK(botRoomName.title({person(), computer("hard")}, "Пролив Ормуз (2)") ==
          "[BOT] vs Hard AI \xC2\xB7 1v1 \xC2\xB7 Пролив Ормуз");
}

TEST_CASE("bot room name: the seats of a host's command line") {
    const BotRoomName botRoomName;
    const LanTestSlotSettingParser parser;
    // The bot host observes: the human and the computer are the seats.
    CHECK(botRoomName.title(parser.seats(2, "hard", "Observer"), "Straight to Hormuz") ==
          "[BOT] vs Hard AI \xC2\xB7 1v1 \xC2\xB7 Straight to Hormuz");
    CHECK(botRoomName.title(parser.seats(2, "easy;easy;easy", "Observer;::1;Random:0:1;Random:0:2;Random:0:2"),
                            "Straight to Hormuz") == "[BOT] vs Easy AI \xC2\xB7 2v2 \xC2\xB7 Straight to Hormuz");
    CHECK(botRoomName.hostName(parser.seats(2, "hard;hard;hard", "Observer"), 20) == "[BOT] FFA Hard AI");
}
