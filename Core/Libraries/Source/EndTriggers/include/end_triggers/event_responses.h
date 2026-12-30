#pragma once

#include <cstdint>

namespace etg {

    // What an engine event gives its triggers: event.object(), event.killer() and event.attacker() (object
    // IDs, 0: none), event.death_type() (the engine's DeathType), event.kill_scored() (0 or 1) and
    // event.attacking_player() and event.player() (player indexes, -1: none).
    struct EventResponses {
        std::int32_t object = 0;
        std::int32_t killer = 0;
        std::int32_t deathType = 0;
        std::int32_t killScored = 0;
        std::int32_t attacker = 0;
        std::int32_t attackingPlayer = -1;
        std::int32_t player = -1;

        bool operator==(const EventResponses&) const = default;
    };
}
