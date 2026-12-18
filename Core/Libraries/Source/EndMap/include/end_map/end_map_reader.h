#pragma once

// Reads an END map file from memory (END-TRIGGERS-DESIGN.md 7.2, "Untrusted input"). A map comes
// from other players, so the file is never opened as a path and nothing in it is trusted:
// - its header is checked first (size, magic, page size, application id, format version);
// - the bytes are handed to sqlite3_deserialize (DatabaseImage), read-only, on a connection hardened before the
//   first query: SQLITE_DBCONFIG_DEFENSIVE on, TRUSTED_SCHEMA, triggers and views off, no
//   extension loading (the pinned SQLite is built without it), tight sqlite3_limits;
// - PRAGMA quick_check, then the exact schema: the same tables and autoindexes as the writer makes,
//   nothing else, every table's columns (name, type, not null, default, primary key, hidden) as
//   defined; then every value's storage type;
// - only plain SELECTs of known tables, in primary key order; the result checked by ContentChecker.
// Anything else is a ReadError, never a crash. A text value is read up to its first zero byte (as
// every reader of the content sees it); the identity is computed from what was read.

#include "map_content.h"
#include "read_error.h"
#include "read_limits.h"

#include <string>
#include <variant>

namespace end_map {

    class EndMapReader {
      public:
        // Takes the file's bytes (SQLite reads them in place while the content is read).
        std::variant<MapContent, ReadError> read(std::string bytes, const ReadLimits& readLimits = {}) const;
    };
}
