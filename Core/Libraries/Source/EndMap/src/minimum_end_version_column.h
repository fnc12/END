#pragma once

// END @feature fnc12 18/12/2026 map_info.minimum_end_version: the first END release that reads the file's format
// version ("0.1.6", FormatVersionRule::minimumEndVersion), next to format_version, so an END too old for the map can say
// exactly which END it needs ("needs END 0.1.6 or newer", FormatVersionProbe::minimumEndVersion) instead of only
// "needs a newer END". Only a file of a format version above Format::firstVersion has the column: a version 1 file
// stays byte for byte as before. The column is the last of map_info, added by the writer after sqlite_orm made the
// table (the format's other columns are sqlite_orm's), so it is SQL of its own, through the C API like the writer's
// serialize and the reader's deserialize.

#include <sqlite3.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace end_map {

    class MinimumEndVersionColumn {
      public:
        static constexpr std::string_view name = "minimum_end_version";

        // The longest version text a file may hold ("65535.65535.65535" and some room).
        static constexpr std::size_t maximumLength = 32;

        // Adds the column to map_info and sets the one row's value; false when SQLite refuses.
        bool add(sqlite3& connection, std::string_view version) const;

        // The value of the file's map_info row: nothing when the table has no such column, no row, or a value that
        // is not version text (isVersionText). The file is untrusted (a map of an END newer than this build).
        std::optional<std::string> read(sqlite3& connection) const;

        // MAJOR.MINOR.PATCH: three numbers of decimal digits, no longer than maximumLength.
        bool isVersionText(std::string_view text) const;

      private:
        using Statement = std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;

        // Null when SQLite cannot prepare the SQL.
        Statement prepare(sqlite3& connection, const std::string& sql) const;
    };
}
