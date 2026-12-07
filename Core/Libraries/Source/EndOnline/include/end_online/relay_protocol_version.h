#pragma once

#include <cstddef>
#include <cstdint>

namespace end_online {

    // The relay protocol this build speaks (the END server's docs/protocol.md). Change it with the
    // wire format, on both sides.
    inline constexpr std::uint16_t relayProtocolVersion = 1;

    // The largest datagram payload the relay carries (the game sends at most 1100 bytes).
    inline constexpr std::size_t maximumRelayPayloadSize = 1200;

}
