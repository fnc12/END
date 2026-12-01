#pragma once

// How much EndMapReader accepts from a file it does not trust.

#include <cstddef>

namespace end_map {

    struct ReadLimits {
        // The whole file. A retail .map is at most a few MB; the side files add little.
        std::size_t maximumFileSize = std::size_t(64) * 1024 * 1024;

        // One value or row (SQLITE_LIMIT_LENGTH): the map_chunks blob is the largest.
        int maximumValueSize = 32 * 1024 * 1024;
    };
}
