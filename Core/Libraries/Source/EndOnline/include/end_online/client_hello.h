#pragma once

#include <string>

namespace end_online {

    // Who the game is, sent once when it connects to the relay (the server's docs/protocol.md, "hello").
    struct ClientHello {
        // The build: its commit and the checksum of its INI data. Only identical builds share a room.
        std::string gameVersion;
        // "development" for the test login; later "apple", "google", "telegram".
        std::string authenticationMethod;
        std::string credential;
        // The player's LAN name, UTF-8.
        std::string nickname;

        bool operator==(const ClientHello&) const = default;
    };

}
