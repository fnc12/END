#pragma once

// A database's whole file image, in and out of SQLite: the one place EndMap calls SQLite's C API, because sqlite_orm has
// no sqlite3_serialize, no sqlite3_deserialize and no sqlite3_db_config but for extension loading. The storage's on_open
// hands its connection to attach(); everything else (the schema, every query, the limits) goes through sqlite_orm.

#include <sqlite3.h>

#include <optional>
#include <string>

namespace end_map {

    class DatabaseImage {
      public:
        // The storage's connection, from its on_open, before the storage runs a query.
        void attach(sqlite3* connection);

        // Hardens the connection for an untrusted file (SQLITE_DBCONFIG_DEFENSIVE on; TRUSTED_SCHEMA, triggers and
        // views off) and gives it `bytes` read-only, as its main database: the bytes must outlive the connection.
        // What SQLite refused, or nothing.
        std::optional<std::string> load(std::string& bytes) const;

        // The main database's bytes; nothing when SQLite cannot serialize it.
        std::optional<std::string> save() const;

      private:
        sqlite3* connection = nullptr;
    };
}
