#pragma once

#include "end_online/game_report.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace end_online {

    // GeneralsX @feature fnc12 13/12/2026 A game report the server takes whatever the game hands in: the map name
    // as clean UTF-8 (invalid sequences, overlong forms, surrogates and control characters dropped, as the server's
    // ClientMessageParser::isCleanUtf8 would refuse them), cut to 64 bytes on a character's boundary, "Unknown map"
    // when nothing is left; the computer players kept to 0..8.
    class GameReportBuilder {
      public:
        static constexpr std::size_t maximumMapNameBytes = 64;
        static constexpr int maximumComputerPlayers = 8;

        GameReport make(std::string_view mapName, std::uint32_t mapCrc, int computerPlayers) const;

        std::string cleanMapName(std::string_view mapName) const;
    };

}
