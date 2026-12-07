#pragma once

#include <cstdint>

namespace end_online {

    // The server's refusal reasons (its docs/protocol.md); `unknown` for any number this build does not know.
    enum class RelayRefusalReason : std::uint8_t {
        unknown = 0,
        protocolMismatch = 1,
        updateRequired = 2,
        authenticationFailed = 3,
        banned = 4,
        serverFull = 5,
        malformedMessage = 6,
        tooManyConnections = 7,
        nicknameTaken = 8,
        rateLimited = 9,
        timedOut = 10,
        kicked = 11,
        shuttingDown = 12,
    };

}
