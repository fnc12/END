#pragma once

// map_info, one row (id 1): what the file is.

#include <cstdint>
#include <string>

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

        // The first END release that reads formatVersion (FormatVersionRule::minimumEndVersion, "0.1.6"), so an END
        // too old for the map can say which END it needs; "" for version 1, whose files have no such column.
        std::string minimumEndVersion;

        bool operator==(const MapInfoRow&) const = default;
    };
}
