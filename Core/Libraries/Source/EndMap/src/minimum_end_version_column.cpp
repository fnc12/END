#include "minimum_end_version_column.h"

#include <memory>

namespace end_map {

    MinimumEndVersionColumn::Statement MinimumEndVersionColumn::prepare(sqlite3& connection,
                                                                        const std::string& sql) const {
        sqlite3_stmt* statement = nullptr;
        if (sqlite3_prepare_v2(&connection, sql.c_str(), int(sql.size()), &statement, nullptr) != SQLITE_OK) {
            sqlite3_finalize(statement);
            return Statement(nullptr, &sqlite3_finalize);
        }
        return Statement(statement, &sqlite3_finalize);
    }

    bool MinimumEndVersionColumn::add(sqlite3& connection, std::string_view version) const {
        const std::string alter =
            "ALTER TABLE map_info ADD COLUMN " + std::string(name) + " TEXT NOT NULL DEFAULT ''";
        if (sqlite3_exec(&connection, alter.c_str(), nullptr, nullptr, nullptr) != SQLITE_OK) {
            return false;
        }
        const Statement update = this->prepare(connection, "UPDATE map_info SET " + std::string(name) + " = ?1");
        if (!update) {
            return false;
        }
        if (sqlite3_bind_text(update.get(), 1, version.data(), int(version.size()), SQLITE_TRANSIENT) != SQLITE_OK) {
            return false;
        }
        return sqlite3_step(update.get()) == SQLITE_DONE;
    }

    std::optional<std::string> MinimumEndVersionColumn::read(sqlite3& connection) const {
        // Fails to prepare when the table has no such column: a file written before 18/12/2026, or not one of ours.
        const Statement select =
            this->prepare(connection, "SELECT " + std::string(name) + " FROM map_info ORDER BY id LIMIT 1");
        if (!select) {
            return std::nullopt;
        }
        if (sqlite3_step(select.get()) != SQLITE_ROW || sqlite3_column_type(select.get(), 0) != SQLITE_TEXT) {
            return std::nullopt;
        }
        const unsigned char* text = sqlite3_column_text(select.get(), 0);
        if (text == nullptr) {
            return std::nullopt;
        }
        std::string version(reinterpret_cast<const char*>(text), std::size_t(sqlite3_column_bytes(select.get(), 0)));
        if (!this->isVersionText(version)) {
            return std::nullopt;
        }
        return version;
    }

    bool MinimumEndVersionColumn::isVersionText(std::string_view text) const {
        if (text.empty() || text.size() > maximumLength) {
            return false;
        }
        int numbers = 0;
        bool inNumber = false;
        for (const char character: text) {
            if (character >= '0' && character <= '9') {
                if (!inNumber) {
                    ++numbers;
                    inNumber = true;
                }
                continue;
            }
            if (character != '.' || !inNumber) {
                return false;
            }
            inNumber = false;
        }
        return inNumber && numbers == 3;
    }
}
