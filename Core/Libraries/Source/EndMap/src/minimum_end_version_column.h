#pragma once

// map_info.minimum_end_version of a file being read (MapInfoRow::minimumEndVersion; schema.h, mapInfoTable): only a
// file of a format version above Format::firstVersion has the column, and one of before 18/12/2026 does not, so the
// reader asks the file whether it has it before it names it in a query.

#include "schema.h"

#include <optional>
#include <string>
#include <string_view>

namespace end_map {

    class MinimumEndVersionColumn {
      public:
        static constexpr std::string_view name = "minimum_end_version";

        // The longest version text a file may hold ("65535.65535.65535" and some room).
        static constexpr std::size_t maximumLength = 32;

        // The file's map_info has the column (PRAGMA table_xinfo).
        bool isIn(ReadingStorage& storage) const;

        // The value of the file's first map_info row: nothing when the table has no such column, no row, or a value
        // that is not version text (isVersionText). The file is untrusted (a map of an END newer than this build).
        std::optional<std::string> read(ReadingStorage& storage) const;

        // MAJOR.MINOR.PATCH: three numbers of decimal digits, no longer than maximumLength.
        bool isVersionText(std::string_view text) const;
    };
}
