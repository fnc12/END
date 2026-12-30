#pragma once

#include <cstdint>

namespace etg {

    // Event responses, as bits: what an event provides and what an event response call needs.
    enum class Responses : std::uint8_t {
        none = 0,
        object = 1,
        killer = 2,
        deathType = 4,
        killScored = 8,
        attacker = 16,
        attackingPlayer = 32,
        player = 64,
    };

    constexpr Responses operator|(Responses leftResponses, Responses rightResponses) {
        return static_cast<Responses>(static_cast<std::uint8_t>(leftResponses) |
                                      static_cast<std::uint8_t>(rightResponses));
    }

    constexpr Responses operator&(Responses leftResponses, Responses rightResponses) {
        return static_cast<Responses>(static_cast<std::uint8_t>(leftResponses) &
                                      static_cast<std::uint8_t>(rightResponses));
    }
}
