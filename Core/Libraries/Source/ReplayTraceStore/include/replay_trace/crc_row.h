#pragma once

// The table "crcs": A logic CRC compared with the replay's (crc_frame: the frame the CRC is of).

#include <cstdint>

namespace replay_trace {

    struct CrcRow {
        std::int64_t sequence = 0;

        std::int64_t frame = 0;

        std::int64_t crcFrame = 0;

        std::int64_t crc = 0;

        std::int64_t replayCrc = 0;

        bool matchesReplay = false;

        bool operator==(const CrcRow&) const = default;
    };
}
