#include "end_map/end_map_writer.h"

#include "end_map/content_checker.h"
#include "end_map/format.h"
#include "end_map/format_version_rule.h"
#include "database_image.h"
#include "schema.h"

#include <fstream>
#include <system_error>
#include <type_traits>

namespace end_map {

    template<class Storage>
    std::variant<std::string, WriteError> EndMapWriter::writeStorage(Storage& storage,
                                                                     const DatabaseImage& databaseImage,
                                                                     const MapContent& mapContent) const {
        storage.sync_schema();
        storage.pragma.application_id(Format::applicationId);
        // The content's own version (FormatVersionRule), checked by ContentChecker.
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
            if constexpr (std::is_same_v<Storage, SlotRulesWritingStorage> ||
                          std::is_same_v<Storage, StartingMoneyWritingStorage>) {
                for (const auto& mapSlotRow: mapContent.mapSlots) {
                    storage.replace(mapSlotRow);
                }
                for (const auto& mapRuleRow: mapContent.mapRules) {
                    storage.replace(mapRuleRow);
                }
            }
            return true;
        });
        storage.vacuum();
        std::optional<std::string> bytes = databaseImage.save();
        if (!bytes) {
            return WriteError{"not written: SQLite could not serialize the database"};
        }
        return std::move(*bytes);
    }

    std::variant<std::string, WriteError> EndMapWriter::write(const MapContent& mapContent) const {
        const ContentChecker contentChecker;
        if (auto problem = contentChecker.check(mapContent)) {
            return WriteError{"not written: " + *problem};
        }
        try {
            DatabaseImage databaseImage;
            const auto onOpen = sqlite_orm::on_open([&databaseImage](sqlite3* database) {
                databaseImage.attach(database);
            });
            // Version 4 and above: the slot rules tables, map_slots with starting_money.
            if (mapContent.mapInfo.formatVersion >= FormatVersionRule::startingMoneyAndGeneralPowersVersion) {
                auto storage = makeStartingMoneyWritingStorage(":memory:",
                                                               sqlite_orm::connection_control{.open_forever = true},
                                                               onOpen);
                return this->writeStorage(storage, databaseImage, mapContent);
            }
            // Version 3: the slot rules tables, map_slots without starting_money (byte for byte as before it).
            if (mapContent.mapInfo.formatVersion == FormatVersionRule::slotRulesVersion) {
                auto storage = makeSlotRulesWritingStorage(":memory:",
                                                           sqlite_orm::connection_control{.open_forever = true},
                                                           onOpen);
                return this->writeStorage(storage, databaseImage, mapContent);
            }
            // A version 1 file has no minimum_end_version: byte for byte as before the column.
            if (mapContent.mapInfo.formatVersion == Format::firstVersion) {
                auto storage = makeWritingStorage(firstVersionMapInfoTable(),
                                                  ":memory:",
                                                  sqlite_orm::connection_control{.open_forever = true},
                                                  onOpen);
                return this->writeStorage(storage, databaseImage, mapContent);
            }
            auto storage = makeWritingStorage(mapInfoTable(),
                                              ":memory:",
                                              sqlite_orm::connection_control{.open_forever = true},
                                              onOpen);
            return this->writeStorage(storage, databaseImage, mapContent);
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
