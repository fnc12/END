#pragma once

// The table "radar_events": radar.create_event of an END trigger.

#include <cstdint>
#include <string>

namespace replay_trace {

    struct RadarEventRow {
        std::int64_t sequence = 0;

        std::int64_t frame = 0;

        std::string radarEventType;

        std::int64_t objectID = 0;

        std::int64_t x = 0;

        std::int64_t y = 0;

        bool operator==(const RadarEventRow&) const = default;
    };
}
