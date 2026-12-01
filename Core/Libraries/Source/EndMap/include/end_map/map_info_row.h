#pragma once

// map_info, one row (id 1): what the file is.

#include <cstdint>

namespace end_map {

    struct MapInfoRow {
        std::int64_t id = 1;

        // Format::version.
        std::int64_t formatVersion = 0;

        // Game, as its number.
        std::int64_t game = 0;

        // EaMapConverter::version for a map made by the converter (an EA map, or the editor's "Save
        // as END map"); 0 for a map written without it.
        std::int64_t converterVersion = 0;

        bool operator==(const MapInfoRow&) const = default;
    };
}
