#pragma once

#include <cstdint>
#include <string>

namespace end_online {

    // A datagram another player sent to one of this game's ports (addresses in host byte order).
    struct RelayDatagram {
        std::uint32_t sourceAddress = 0;
        std::uint16_t sourcePort = 0;
        std::uint16_t destinationPort = 0;
        std::string payload;

        bool operator==(const RelayDatagram&) const = default;
    };

}
