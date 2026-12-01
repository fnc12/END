// The core runs on the project's pinned SQLite (cmake/sqlite.cmake), never the system's.
#include "pinned_sqlite.h"

#include "end_editor/editor_core_c.h"

#include <catch2/catch_test_macros.hpp>

#include <sqlite3.h>

#include <string>
#include <string_view>

TEST_CASE("SQLite: the linked library is the pinned release with its options", "[sqlite]") {
    CHECK(end_editor::pinnedSqliteMismatch().empty());
    CHECK(std::string_view(sqlite3_libversion()) == END_SQLITE_PINNED_VERSION);
    CHECK(sqlite3_libversion_number() == END_SQLITE_PINNED_VERSION_NUMBER);
    CHECK(std::string_view(sqlite3_sourceid()) == SQLITE_SOURCE_ID);
    CHECK(sqlite3_compileoption_used("OMIT_LOAD_EXTENSION") == 1);
    CHECK(sqlite3_compileoption_used("DQS=0") == 1);
    CHECK(sqlite3_compileoption_used("DEFAULT_FOREIGN_KEYS") == 1);
    // The clients compare their own SQLite with this.
    CHECK(std::string_view(end_editor_sqlite_version()) == END_SQLITE_PINNED_VERSION);
}

TEST_CASE("SQLite: double quotes are identifiers only (SQLITE_DQS=0)", "[sqlite]") {
    sqlite3* db = nullptr;
    REQUIRE(sqlite3_open_v2(":memory:", &db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr) == SQLITE_OK);
    sqlite3_stmt* statement = nullptr;
    CHECK(sqlite3_prepare_v2(db, "SELECT \"not a column\"", -1, &statement, nullptr) == SQLITE_ERROR);
    sqlite3_finalize(statement);
    sqlite3_close(db);
}
