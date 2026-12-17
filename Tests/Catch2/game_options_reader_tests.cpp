// GeneralsX @feature fnc12 13/12/2026 A game's options string split into its entries (GameNetwork/GameOptionsReader.h):
// a key from a newer game or host is skipped, so a 0.1.1 client still reads the rest.
#include <catch2/catch_all.hpp>

#include "GameNetwork/GameOptionsReader.h"

namespace {
    // What the 0.1.1 bot host sends (GameInfoToAsciiString), the slot list shortened.
    constexpr const char* botRoomOptions =
        "US=1;M=154maps/straight to hormuz.endmap;MC=1A2B3C4D;MS=123456;SD=4242;C=100;SR=0;SC=10000;O=N;DH=Y;"
        "S=H[BOT] END,0,0,TT,-1,-1,-1,-1,1:HPlayer,0,0,TT,-1,-1,-1,-1,1:CH:X:X:X:X:X:;";

    std::vector<std::string> keysOf(const GameOptionsReading& reading) {
        std::vector<std::string> keys;
        for (const GameOptionsEntry& entry: reading.entries) {
            keys.push_back(entry.key);
        }
        return keys;
    }
}

TEST_CASE("game options reader: the options of today's bot room, every key known") {
    const GameOptionsReading reading = GameOptionsReader().read(botRoomOptions);
    CHECK(reading.ok);
    CHECK(reading.skippedKeys.empty());
    CHECK(keysOf(reading) == std::vector<std::string>{"US", "M", "MC", "MS", "SD", "C", "SR", "SC", "O", "DH", "S"});
    CHECK(reading.entries.at(1).value == "154maps/straight to hormuz.endmap");
    CHECK(reading.entries.at(10).value.rfind("H[BOT] END,", 0) == 0);
}

TEST_CASE("game options reader: an unknown key is skipped, the rest still read") {
    const std::string options = std::string("LH=Y;") + botRoomOptions + "ZZ=1,2,3;";
    const GameOptionsReading reading = GameOptionsReader().read(options);
    CHECK(reading.ok);
    CHECK(reading.skippedKeys == std::vector<std::string>{"LH", "ZZ"});
    CHECK(keysOf(reading) == std::vector<std::string>{"US", "M", "MC", "MS", "SD", "C", "SR", "SC", "O", "DH", "S"});
}

TEST_CASE("game options reader: an unknown key without a value is skipped too") {
    const GameOptionsReading reading = GameOptionsReader().read("US=1;XY=;NEW;SD=7;");
    CHECK(reading.ok);
    CHECK(reading.skippedKeys == std::vector<std::string>{"XY", "NEW"});
    CHECK(keysOf(reading) == std::vector<std::string>{"US", "SD"});
    CHECK(reading.entries.at(1).value == "7");
}

TEST_CASE("game options reader: a known key without a value makes the options bad") {
    CHECK_FALSE(GameOptionsReader().read("US=1;SD=;C=100;").ok);
    CHECK_FALSE(GameOptionsReader().read("US=1;DH;").ok);
}

TEST_CASE("game options reader: split as strtok did") {
    const GameOptionsReading reading = GameOptionsReader().read(";;M=a=b;\nSD=\n5\nrest;=C=100");
    CHECK(reading.ok);
    // the value is everything after the first '=' up to a newline; leading separators are skipped
    REQUIRE(reading.entries.size() == 2);
    CHECK(reading.entries.at(0).key == "M");
    CHECK(reading.entries.at(0).value == "a=b");
    CHECK(reading.entries.at(1).key == "C");
    CHECK(reading.entries.at(1).value == "100");
    CHECK(reading.skippedKeys == std::vector<std::string>{"\nSD"});
}

TEST_CASE("game options reader: the known keys, case matters") {
    const GameOptionsReader reader;
    for (const char* key: {"US", "M", "MC", "MS", "SD", "C", "SR", "SC", "O", "DH", "S"}) {
        CHECK(reader.isKnownKey(key));
    }
    CHECK_FALSE(reader.isKnownKey("dh"));
    CHECK_FALSE(reader.isKnownKey("LH"));
    CHECK_FALSE(reader.isKnownKey(""));
}
