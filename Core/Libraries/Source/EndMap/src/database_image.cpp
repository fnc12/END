#include "database_image.h"

#include <utility>

namespace end_map {

    void DatabaseImage::attach(sqlite3* connection) {
        this->connection = connection;
    }

    std::optional<std::string> DatabaseImage::load(std::string& bytes) const {
        if (this->connection == nullptr) {
            return "no connection";
        }
        for (const auto& [option, value]: {std::pair{SQLITE_DBCONFIG_DEFENSIVE, 1},
                                           std::pair{SQLITE_DBCONFIG_TRUSTED_SCHEMA, 0},
                                           std::pair{SQLITE_DBCONFIG_ENABLE_TRIGGER, 0},
                                           std::pair{SQLITE_DBCONFIG_ENABLE_VIEW, 0}}) {
            if (sqlite3_db_config(this->connection, option, value, static_cast<int*>(nullptr)) != SQLITE_OK) {
                return "SQLite refused the defensive configuration";
            }
        }
        const auto size = sqlite3_int64(bytes.size());
        const int result = sqlite3_deserialize(this->connection,
                                               "main",
                                               reinterpret_cast<unsigned char*>(bytes.data()),
                                               size,
                                               size,
                                               SQLITE_DESERIALIZE_READONLY);
        if (result != SQLITE_OK) {
            return std::string("SQLite cannot open the bytes: ") + sqlite3_errstr(result);
        }
        return std::nullopt;
    }

    std::optional<std::string> DatabaseImage::save() const {
        if (this->connection == nullptr) {
            return std::nullopt;
        }
        sqlite3_int64 size = 0;
        unsigned char* image = sqlite3_serialize(this->connection, "main", &size, 0);
        if (image == nullptr) {
            return std::nullopt;
        }
        std::string bytes(reinterpret_cast<const char*>(image), std::size_t(size));
        sqlite3_free(image);
        return bytes;
    }
}
