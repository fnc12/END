// GeneralsX @feature fnc12 07/12/2026 END online: the relay messages (Core/Libraries/Source/EndOnline), as the
// END server's docs/protocol.md has them.
#include <catch2/catch_all.hpp>

#include "end_online/client_frame_writer.h"
#include "end_online/server_message_parser.h"

#include <random>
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

TEST_CASE("EndOnline: the client's messages, byte for byte") {
    const ClientFrameWriter writer;
    CHECK(writer.portBinding(8086) == bytes({0x02, 0x1F, 0x96}));
    CHECK(writer.portUnbinding(8088) == bytes({0x03, 0x1F, 0x98}));
    CHECK(writer.datagram(8088, 0x0A000102, 8086, "xy") ==
          bytes({0x04, 0x1F, 0x98, 0x0A, 0x00, 0x01, 0x02, 0x1F, 0x96, 'x', 'y'}));
    CHECK(writer.ping("ab") == bytes({0x05, 'a', 'b'}));
    ClientHello hello;
    hello.gameVersion = "v";
    hello.authenticationMethod = "dev";
    hello.credential = "c";
    hello.nickname = "N";
    CHECK(writer.hello(hello) == bytes({0x01, 0x00, 0x01, 0x01, 'v', 0x03, 'd', 'e', 'v', 0x00, 0x01, 'c', 0x01, 'N'}));
}

TEST_CASE("EndOnline: the server's messages are parsed") {
    const ServerMessageParser parser;
    const auto welcome =
        parser.parse(bytes({0x81, 0x0A, 0x00, 0x01, 0x05, 0xFF, 0xFF, 0xFF, 0x00, 0, 0, 0, 1, 0, 2, 'h', 'i'}));
    REQUIRE(welcome.has_value());
    CHECK(std::get<RelayWelcome>(*welcome) == RelayWelcome{0x0A000105u, 0xFFFFFF00u, 1, "hi"});
    const auto refusal = parser.parse(bytes({0x82, 0x08, 0x00, 0x02, 'n', 'o'}));
    REQUIRE(refusal.has_value());
    CHECK(std::get<RelayRefusal>(*refusal) == RelayRefusal{RelayRefusalReason::nicknameTaken, "no"});
    const auto unknownReason = parser.parse(bytes({0x82, 0x63, 0x00, 0x00}));
    REQUIRE(unknownReason.has_value());
    CHECK(std::get<RelayRefusal>(*unknownReason).relayRefusalReason == RelayRefusalReason::unknown);
    const auto datagram = parser.parse(bytes({0x84, 0x0A, 0x00, 0x01, 0x02, 0x1F, 0x98, 0x1F, 0x96, 'p'}));
    REQUIRE(datagram.has_value());
    CHECK(std::get<RelayDatagram>(*datagram) == RelayDatagram{0x0A000102u, 8088, 8086, "p"});
    const auto pong = parser.parse(bytes({0x85, 't'}));
    REQUIRE(pong.has_value());
    CHECK(std::get<RelayPong>(*pong).token == "t");
}

TEST_CASE("EndOnline: malformed server messages are nothing") {
    const ServerMessageParser parser;
    CHECK_FALSE(parser.parse("").has_value());
    CHECK_FALSE(parser.parse(bytes({0x99})).has_value());
    CHECK_FALSE(parser.parse(bytes({0x81, 0x0A, 0x00})).has_value());
    CHECK_FALSE(parser.parse(bytes({0x81, 0, 0, 0, 0, 0xFF, 0xFF, 0xFF, 0x00, 0, 0, 0, 1, 0, 0})).has_value());
    CHECK_FALSE(
        parser.parse(bytes({0x81, 0x0A, 0x00, 0x01, 0x05, 0xFF, 0xFF, 0xFF, 0x00, 0, 0, 0, 1, 0, 5, 'h'})).has_value());
    CHECK_FALSE(parser.parse(bytes({0x82, 0x01, 0x00, 0x05, 'x'})).has_value());
    CHECK_FALSE(parser.parse(bytes({0x84, 0x0A, 0x00, 0x01, 0x02, 0x1F, 0x98, 0x1F, 0x96})).has_value());
    CHECK_FALSE(parser.parse(bytes({0x84, 0x0A, 0x00, 0x01, 0x02, 0x00, 0x00, 0x1F, 0x96, 'p'})).has_value());
    std::string tooLarge = bytes({0x84, 0x0A, 0x00, 0x01, 0x02, 0x1F, 0x98, 0x1F, 0x96});
    tooLarge.append(1201, 'p');
    CHECK_FALSE(parser.parse(tooLarge).has_value());
}

TEST_CASE("EndOnline: the parser survives random messages") {
    const ServerMessageParser parser;
    std::mt19937 generator(7);
    for (int round = 0; round < 100000; ++round) {
        std::string message;
        const int length = static_cast<int>(generator() % 40);
        for (int index = 0; index < length; ++index) {
            message.push_back(static_cast<char>(generator()));
        }
        if (!message.empty()) {
            message.at(0) = static_cast<char>(0x80 + generator() % 8);
        }
        const auto parsed = parser.parse(message);
        if (parsed.has_value()) {
            if (const auto* datagram = std::get_if<RelayDatagram>(&*parsed)) {
                REQUIRE(!datagram->payload.empty());
                REQUIRE(datagram->payload.size() <= 1200);
            }
        }
    }
}
