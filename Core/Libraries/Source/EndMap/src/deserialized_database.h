#pragma once

// A file's bytes opened as a database for reading, the way EndMapReader trusts nothing in them: an in-memory
// connection hardened before its first query and given the bytes read-only (DatabaseImage, the one use of SQLite's C
// API), SQLite's limits lowered through sqlite_orm, as is every query.

#include "database_image.h"
#include "end_map/read_error.h"
#include "end_map/read_limits.h"
#include "schema.h"

#include <optional>
#include <string>

namespace end_map {

    // Opens `bytes` (they must outlive the call) and calls use(storage), which returns its ReadError or nothing. A
    // template: `use` is a lambda of the caller's.
    template<class Use>
    std::optional<ReadError> openDeserializedDatabase(std::string& bytes, const ReadLimits& readLimits, Use&& use) {
        DatabaseImage databaseImage;
        std::optional<std::string> loadError = "the connection was not opened";
        auto storage = makeReadingStorage(":memory:",
                                          sqlite_orm::connection_control{.open_forever = true},
                                          sqlite_orm::on_open([&](sqlite3* database) {
                                              databaseImage.attach(database);
                                              loadError = databaseImage.load(bytes);
                                          }));
        if (loadError) {
            return ReadError{ReadErrorKind::corrupt, std::move(*loadError)};
        }
        storage.limit.length(readLimits.maximumValueSize);
        storage.limit.sql_length(100000);
        storage.limit.column(64);
        storage.limit.expr_depth(64);
        storage.limit.compound_select(4);
        storage.limit.vdbe_op(100000);
        storage.limit.function_arg(8);
        storage.limit.attached(0);
        storage.limit.like_pattern_length(64);
        storage.limit.variable_number(64);
        storage.limit.trigger_depth(1);
        storage.limit.worker_threads(0);
        return use(storage);
    }
}
