#pragma once

#include <string>

namespace end_editor {

    // The SQLite the core runs on must be the project's pinned build (cmake/sqlite.cmake): its header,
    // the library linked at run time (sqlite3_libversion, sqlite3_sourceid) and the fixed compile
    // options. Returns "" when it is, otherwise what differs. end_editor_initialize() refuses to start
    // on a mismatch.
    std::string pinnedSqliteMismatch();

}
