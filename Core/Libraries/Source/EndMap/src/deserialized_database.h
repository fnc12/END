#pragma once

// A file's bytes opened as a database for reading, the way EndMapReader trusts nothing in them: an
// in-memory connection hardened before its first query, the bytes given to it read-only with
// sqlite3_deserialize, SQLite's limits lowered. sqlite_orm has no deserialize and no
// sqlite3_db_config, so those are the C API calls of the reader, here and nowhere else; the limits
// and every query go through sqlite_orm.

#include "end_map/read_error.h"
#include "end_map/read_limits.h"
#include "schema.h"

#include <optional>
#include <string>

namespace end_map {

    // Opens `bytes` (they must outlive the call) and calls use(storage, connection), which returns its ReadError
    // or nothing. A template: `use` is a generic lambda over the storage type. END @feature fnc12 18/12/2026 The
    // connection too, for the one column sqlite_orm does not map (MinimumEndVersionColumn).
    template<class Use>
    std::optional<ReadError> openDeserializedDatabase(std::string& bytes, const ReadLimits& readLimits, Use&& use) {
        int deserializeResult = SQLITE_ERROR;
        int configurationResult = SQLITE_OK;
        sqlite3* connection = nullptr;
        auto storage = makeReadingStorage(
            ":memory:",
            sqlite_orm::connection_control{.open_forever = true},
            sqlite_orm::on_open([&](sqlite3* database) {
                connection = database;
                for (const auto& [option, value]: {std::pair{SQLITE_DBCONFIG_DEFENSIVE, 1},
                                                   std::pair{SQLITE_DBCONFIG_TRUSTED_SCHEMA, 0},
                                                   std::pair{SQLITE_DBCONFIG_ENABLE_TRIGGER, 0},
                                                   std::pair{SQLITE_DBCONFIG_ENABLE_VIEW, 0}}) {
                    if (sqlite3_db_config(database, option, value, static_cast<int*>(nullptr)) != SQLITE_OK) {
                        configurationResult = SQLITE_ERROR;
                    }
                }
                const auto size = sqlite3_int64(bytes.size());
                deserializeResult = sqlite3_deserialize(database,
                                                        "main",
                                                        reinterpret_cast<unsigned char*>(bytes.data()),
                                                        size,
                                                        size,
                                                        SQLITE_DESERIALIZE_READONLY);
            }));
        if (configurationResult != SQLITE_OK) {
            return ReadError{ReadErrorKind::corrupt, "SQLite refused the defensive configuration"};
        }
        if (deserializeResult != SQLITE_OK || connection == nullptr) {
            return ReadError{ReadErrorKind::corrupt,
                             std::string("SQLite cannot open the bytes: ") + sqlite3_errstr(deserializeResult)};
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
        return use(storage, *connection);
    }
}
