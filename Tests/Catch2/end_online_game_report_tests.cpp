// GeneralsX @feature fnc12 13/12/2026 END online: the game report (client message 0x06) and the server's features
// message (0x88), as the END server's docs/protocol.md has them, and a report the server always takes
// (end_online::GameReportBuilder).
#include <catch2/catch_all.hpp>

#include "end_online/client_frame_writer.h"
#include "end_online/game_report_builder.h"
#include "end_online/server_message_parser.h"

#include <string>

using namespace end_online;

namespace {
    std::string bytes(std::initializer_list<int> values) {
        std::string text;
        for (const int value: values) {
            text.push_back(static_cast<char>(value));
        }
        return text;
    }
}

TEST_CASE("EndOnline: the game report, byte for byte") {
    GameReport gameReport;
    gameReport.mapName = "Hz";
    gameReport.mapCrc = 0xF9881FC1;
    gameReport.computerPlayers = 3;
    CHECK(ClientFrameWriter().gameReport(gameReport) == bytes({0x06, 0x02, 'H', 'z', 0xF9, 0x88, 0x1F, 0xC1, 0x03}));
}

TEST_CASE("EndOnline: the server's features message") {
    const ServerMessageParser parser;
    const auto takesReports = parser.parse(bytes({0x88, 0x00, 0x00, 0x00, 0x01}));
    REQUIRE(takesReports.has_value());
    REQUIRE(std::holds_alternative<RelayFeatures>(*takesReports));
    CHECK(std::get<RelayFeatures>(*takesReports).takesGameReports());
    const auto nothing = parser.parse(bytes({0x88, 0x00, 0x00, 0x00, 0x00}));
    REQUIRE(nothing.has_value());
    CHECK_FALSE(std::get<RelayFeatures>(*nothing).takesGameReports());
    // Unknown bits are kept and ignored.
    CHECK(std::get<RelayFeatures>(*parser.parse(bytes({0x88, 0x80, 0x00, 0x00, 0x03}))).takesGameReports());
    // Truncated or too long: no message.
    CHECK_FALSE(parser.parse(bytes({0x88, 0x00, 0x01})).has_value());
    CHECK_FALSE(parser.parse(bytes({0x88, 0x00, 0x00, 0x00, 0x01, 0x00})).has_value());
    // Member and member left stay unknown types: dropped, as before.
    CHECK_FALSE(parser.parse(bytes({0x86, 0x0A, 0x00, 0x01, 0x02, 0x01, 0x01, 'B'})).has_value());
    CHECK_FALSE(parser.parse(bytes({0x87, 0x0A, 0x00, 0x01, 0x02})).has_value());
    // Without a features message nothing is taken.
    CHECK_FALSE(RelayFeatures().takesGameReports());
}

TEST_CASE("EndOnline: a game report stays within the server's limits") {
    const GameReportBuilder builder;
    const GameReport gameReport = builder.make("Straight to Hormuz", 0x1234, 3);
    CHECK(gameReport.mapName == "Straight to Hormuz");
    CHECK(gameReport.mapCrc == 0x1234);
    CHECK(gameReport.computerPlayers == 3);
    CHECK(builder.make("Map", 0, 11).computerPlayers == 8);
    CHECK(builder.make("Map", 0, -1).computerPlayers == 0);
    // Nothing left: a name all the same (the server takes 1..64 bytes).
    CHECK(builder.make("", 0, 0).mapName == "Unknown map");
    CHECK(builder.cleanMapName("\x01\x1F\x7F") == "Unknown map");
}

TEST_CASE("EndOnline: a game report's map name is clean UTF-8 of at most 64 bytes") {
    const GameReportBuilder builder;
    // Control characters (C0, DEL, C1) go; Cyrillic stays.
    CHECK(builder.cleanMapName("Map\tOne\x7F") == "MapOne");
    CHECK(builder.cleanMapName("A\xC2\x85"
                               "B") == "AB");
    CHECK(builder.cleanMapName("Пролив Ормуз") == "Пролив Ормуз");
    // Invalid UTF-8: a stray continuation byte, a cut sequence, an overlong form, a surrogate.
    CHECK(builder.cleanMapName("A\x80"
                               "B") == "AB");
    CHECK(builder.cleanMapName("AB\xD0") == "AB");
    CHECK(builder.cleanMapName("A\xC0\xAF"
                               "B") == "AB");
    CHECK(builder.cleanMapName("A\xED\xA0\x80"
                               "B") == "AB");
    // 64 bytes at most, never half a character: 40 two-byte letters keep 32.
    std::string longName;
    for (int letter = 0; letter < 40; ++letter) {
        longName.append("Ж");
    }
    const std::string cut = builder.cleanMapName(longName);
    CHECK(cut.size() == 64);
    CHECK(cut == longName.substr(0, 64));
    CHECK(builder.cleanMapName(std::string(100, 'x')).size() == 64);
}
