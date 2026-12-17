#pragma once

#include "end_online/client_hello.h"
#include "end_online/game_report.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace end_online {

    // Builds the messages the game sends to the relay (the server's docs/protocol.md). Strings that do
    // not fit their length prefix are cut; the server refuses what breaks its limits.
    class ClientFrameWriter {
      public:
        std::string hello(const ClientHello& clientHello) const;

        std::string portBinding(std::uint16_t port) const;

        std::string portUnbinding(std::uint16_t port) const;

        std::string datagram(std::uint16_t sourcePort,
                             std::uint32_t destinationAddress,
                             std::uint16_t destinationPort,
                             std::string_view payload) const;

        std::string ping(std::string_view token) const;

        // GeneralsX @feature fnc12 13/12/2026 0x06, only to a server whose features take it (RelayFeatures).
        std::string gameReport(const GameReport& gameReport) const;
    };

}
