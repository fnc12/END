#include "end_map/end_map_writer.h"

#include "end_map/content_checker.h"
#include "end_map/format.h"
#include "end_map/format_version_rule.h"
#include "minimum_end_version_column.h"
#include "schema.h"

#include <fstream>
#include <system_error>

namespace end_map {

    std::variant<std::string, WriteError> EndMapWriter::write(const MapContent& mapContent) const {
        const ContentChecker contentChecker;
        if (auto problem = contentChecker.check(mapContent)) {
            return WriteError{"not written: " + *problem};
        }
        try {
            sqlite3* connection = nullptr;
            auto storage = makeWritingStorage(":memory:",
                                              sqlite_orm::connection_control{.open_forever = true},
                                              sqlite_orm::on_open([&connection](sqlite3* database) {
                                                  connection = database;
                                              }));
            storage.sync_schema();
            storage.pragma.application_id(Format::applicationId);
            // END @feature fnc12 17/12/2026 The content's own version (FormatVersionRule), checked above.
            storage.pragma.user_version(int(mapContent.mapInfo.formatVersion));
            storage.transaction([&] {
                storage.replace(mapContent.mapInfo);
                storage.replace(mapContent.mapChunks);
                for (const auto& mapIniRow: mapContent.mapIni) {
                    storage.replace(mapIniRow);
                }
                for (const auto& mapStringRow: mapContent.mapStrings) {
                    storage.replace(mapStringRow);
                }
                for (const auto& mapFileRow: mapContent.mapFiles) {
                    storage.replace(mapFileRow);
                }
                for (const auto& triggerCategoryRow: mapContent.triggerCategories) {
                    storage.replace(triggerCategoryRow);
                }
                for (const auto& triggerVariableRow: mapContent.triggerVariables) {
                    storage.replace(triggerVariableRow);
                }
                for (const auto& triggerRow: mapContent.triggers) {
                    storage.replace(triggerRow);
                }
                for (const auto& predefinedInitialRow: mapContent.predefinedInitials) {
                    storage.replace(predefinedInitialRow);
                }
                return true;
            });
            // END @feature fnc12 18/12/2026 A file of a newer format version says which END reads it, for an END too
            // old for it (MinimumEndVersionColumn); a version 1 file has no such column.
            const FormatVersionRule formatVersionRule;
            const std::string_view minimumEndVersion =
                formatVersionRule.minimumEndVersion(mapContent.mapInfo.formatVersion);
            if (!minimumEndVersion.empty()) {
                const MinimumEndVersionColumn minimumEndVersionColumn;
                if (connection == nullptr || !minimumEndVersionColumn.add(*connection, minimumEndVersion)) {
                    return WriteError{"not written: SQLite could not add map_info.minimum_end_version"};
                }
            }
            storage.vacuum();
            // sqlite_orm has no serialize: the one C API call of the writer.
            sqlite3_int64 size = 0;
            auto* image = sqlite3_serialize(connection, "main", &size, 0);
            if (!image) {
                return WriteError{"not written: SQLite could not serialize the database"};
            }
            std::string bytes(reinterpret_cast<const char*>(image), std::size_t(size));
            sqlite3_free(image);
            return bytes;
        } catch (const std::system_error& systemError) {
            return WriteError{std::string("not written: ") + systemError.what()};
        }
    }

    std::optional<WriteError> EndMapWriter::writeFile(const MapContent& mapContent,
                                                      const std::filesystem::path& path) const {
        auto written = this->write(mapContent);
        if (auto* writeError = std::get_if<WriteError>(&written)) {
            return std::move(*writeError);
        }
        const auto& bytes = std::get<std::string>(written);
        std::error_code errorCode;
        if (path.has_parent_path()) {
            std::filesystem::create_directories(path.parent_path(), errorCode);
        }
        auto temporary = path;
        temporary += ".saving";
        {
            std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
            file.write(bytes.data(), std::streamsize(bytes.size()));
            if (!file) {
                file.close();
                std::filesystem::remove(temporary, errorCode);
                return WriteError{"cannot write " + temporary.string()};
            }
        }
        std::filesystem::rename(temporary, path, errorCode);
        if (errorCode) {
            auto message = "cannot write " + path.string() + ": " + errorCode.message();
            std::filesystem::remove(temporary, errorCode);
            return WriteError{std::move(message)};
        }
        return std::nullopt;
    }
}
