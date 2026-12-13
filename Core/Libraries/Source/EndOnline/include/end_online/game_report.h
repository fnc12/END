#pragma once

#include <cstdint>
#include <string>

namespace end_online {

    // GeneralsX @feature fnc12 13/12/2026 The game report (client message 0x06, the server's docs/protocol.md and
    // docs/statistics.md): the map of the match being played and its number of computer players, once per match,
    // for the server's anonymous match statistics. Made by GameReportBuilder, which keeps it within the server's
    // limits (a report outside them would end the connection).
    struct GameReport {
        std::string mapName;               // 1..64 bytes of UTF-8 without control characters
        std::uint32_t mapCrc = 0;
        std::uint8_t computerPlayers = 0;  // 0..8

        bool operator==(const GameReport&) const = default;
    };

}
