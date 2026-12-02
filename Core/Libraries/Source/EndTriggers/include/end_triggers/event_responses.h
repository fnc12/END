#pragma once

#include <cstdint>

namespace etg {

    // What an engine event gives its triggers: event.unit() and event.killer() (object IDs, 0: none).
    struct EventResponses {
        std::int32_t unit = 0;
        std::int32_t killer = 0;

        bool operator==(const EventResponses&) const = default;
    };
}
