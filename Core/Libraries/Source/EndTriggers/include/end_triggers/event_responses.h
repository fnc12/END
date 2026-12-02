#pragma once

#include <cstdint>

namespace etg {

    // What an engine event gives its triggers: event.object() and event.killer() (object IDs, 0: none),
    // event.death_type() (the engine's DeathType) and event.kill_scored() (0 or 1).
    struct EventResponses {
        std::int32_t object = 0;
        std::int32_t killer = 0;
        std::int32_t deathType = 0;
        std::int32_t killScored = 0;

        bool operator==(const EventResponses&) const = default;
    };
}
