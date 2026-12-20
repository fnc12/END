#pragma once

// The constants of the END map file (docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md 7.2, 7.3).

#include <cstdint>
#include <string_view>

namespace end_map {

    struct Format {
        // The first 16 bytes of every SQLite database file: how a reader tells an END map file from
        // an EA .map (which starts with "CkMp", or a RefPack header when compressed).
        static constexpr std::string_view sqliteHeaderMagic{"SQLite format 3\0", 16};

        // PRAGMA application_id (header bytes 68..71, big endian): "ENDM".
        static constexpr std::int32_t applicationId = 0x454E444D;

        // PRAGMA user_version (header bytes 60..63) and map_info.format_version: the newest format
        // version this library reads and writes (END @feature fnc12 17/12/2026: 2, FormatVersionRule).
        static constexpr std::int32_t version = 2;
        // END @feature fnc12 17/12/2026 The oldest it reads: every version from it to version (a map is
        // written as the version its content needs, FormatVersionRule).
        static constexpr std::int32_t firstVersion = 1;

        // The page size of every file the writer makes; the reader refuses others.
        static constexpr int pageSize = 4096;

        // The file name extension, lowercase (Linux is case sensitive): Maps/<name>/<name>.endmap.
        static constexpr std::string_view extension = ".endmap";
    };
}
