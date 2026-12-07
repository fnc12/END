#pragma once

#include <cstdint>
#include <string>

namespace end_online {

    // The relay accepted the game: its address on the room's virtual LAN (host byte order).
    struct RelayWelcome {
        std::uint32_t virtualAddress = 0;
        std::uint32_t netmask = 0;
        std::uint32_t roomNumber = 0;
        std::string messageOfTheDay;

        bool operator==(const RelayWelcome&) const = default;
    };

}
