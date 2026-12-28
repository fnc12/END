#include "end_map/end_map_reader.h"

#include "deserialized_database.h"
#include "end_map/content_checker.h"
#include "end_map/end_map_writer.h"
#include "end_map/format.h"
#include "end_map/format_version_rule.h"
#include "end_map/game.h"
#include "end_map/map_file_names.h"
#include "end_map/map_rule_names.h"
#include "file_header_checker.h"
#include "minimum_end_version_column.h"
#include "schema_layout.h"
#include "schema_description.h"

#include <algorithm>
#include <tuple>
#include <exception>
#include <stdexcept>
#include <string_view>
#include <system_error>

namespace end_map {

    namespace {
        // The file's objects (type, name, table), in a fixed order.
        template<class Storage>
        std::vector<sqlite_orm::sqlite_master> schemaObjects(Storage& storage) {
            using namespace sqlite_orm;
            return storage.template get_all<sqlite_master>(
                multi_order_by(order_by(&sqlite_master::type), order_by(&sqlite_master::name)));
        }

        // Type, name and table; a virtual table (root page 0) is never one of the format's.
        bool sameObject(const sqlite_orm::sqlite_master& left, const sqlite_orm::sqlite_master& right) {
            return left.type == right.type && left.name == right.name && left.tbl_name == right.tbl_name &&
                   (left.rootpage == 0) == (right.rootpage == 0);
        }

        bool sameColumn(const sqlite_orm::table_xinfo& left, const sqlite_orm::table_xinfo& right) {
            return left.cid == right.cid && left.name == right.name && left.type == right.type &&
                   left.notnull == right.notnull && left.dflt_value == right.dflt_value && left.pk == right.pk &&
                   left.hidden == right.hidden;
        }

        // The schema EndMapWriter makes, read back from an empty map it wrote: the reference every
        // file is compared with. Of a version 1 file; of a version 2 one, whose map_info has the column
        // minimum_end_version too (MinimumEndVersionColumn): a map whose map.ini has ExtendModule, the smallest content
        // of version 2; of a version 3 one, with the slot rules tables too: a map with one map rule; of a version 4
        // one, whose map_slots has starting_money too: a map with the map rule general_powers.
        SchemaDescription writerSchema(SchemaLayout schemaLayout) {
            MapContent mapContent;
            mapContent.mapInfo.formatVersion = Format::firstVersion;
            mapContent.mapInfo.game = std::int64_t(Game::zeroHour);
            if (schemaLayout == SchemaLayout::withMinimumEndVersion) {
                constexpr std::string_view extendModule = "ExtendModule";
                mapContent.mapIni.push_back(MapIniRow{0,
                                                      std::string(MapFileNames::mapIni),
                                                      std::vector<char>(extendModule.begin(), extendModule.end())});
            } else if (schemaLayout == SchemaLayout::withSlotRules) {
                mapContent.mapRules.push_back(
                    MapRuleRow{std::string(MapRuleNames::victory), std::string(MapRuleNames::engineVictory)});
            } else if (schemaLayout == SchemaLayout::withStartingMoney) {
                mapContent.mapRules.push_back(
                    MapRuleRow{std::string(MapRuleNames::generalPowers), std::string(MapRuleNames::generalPowersOn)});
            }
            const FormatVersionRule formatVersionRule;
            formatVersionRule.applyTo(mapContent);
            const EndMapWriter endMapWriter;
            auto written = endMapWriter.write(mapContent);
            auto* bytes = std::get_if<std::string>(&written);
            if (!bytes) {
                throw std::logic_error("the END map writer failed: " + std::get<WriteError>(written).message);
            }
            SchemaDescription schemaDescription;
            const auto readError = openDeserializedDatabase(*bytes, ReadLimits{}, [&](ReadingStorage& storage) {
                schemaDescription.objects = schemaObjects(storage);
                for (const auto& object: schemaDescription.objects) {
                    if (object.type == "table") {
                        schemaDescription.columns.push_back(storage.pragma.table_xinfo(object.name));
                    } else {
                        schemaDescription.columns.emplace_back();
                    }
                }
                return std::optional<ReadError>();
            });
            if (readError) {
                throw std::logic_error("the END map writer's file does not open: " + readError->message);
            }
            return schemaDescription;
        }

        const SchemaDescription& referenceSchema(SchemaLayout schemaLayout) {
            static const SchemaDescription withoutMinimumEndVersionSchema =
                writerSchema(SchemaLayout::withoutMinimumEndVersion);
            static const SchemaDescription withMinimumEndVersionSchema =
                writerSchema(SchemaLayout::withMinimumEndVersion);
            static const SchemaDescription withSlotRulesSchema = writerSchema(SchemaLayout::withSlotRules);
            static const SchemaDescription withStartingMoneySchema = writerSchema(SchemaLayout::withStartingMoney);
            switch (schemaLayout) {
                case SchemaLayout::withoutMinimumEndVersion:
                    return withoutMinimumEndVersionSchema;
                case SchemaLayout::withMinimumEndVersion:
                    return withMinimumEndVersionSchema;
                case SchemaLayout::withSlotRules:
                    return withSlotRulesSchema;
                case SchemaLayout::withStartingMoney:
                    return withStartingMoneySchema;
            }
            return withStartingMoneySchema;
        }

        template<class Storage>
        std::optional<ReadError> checkSchema(Storage& storage, SchemaLayout schemaLayout) {
            const auto& reference = referenceSchema(schemaLayout);
            const auto objects = schemaObjects(storage);
            for (const auto& object: objects) {
                const auto found = std::find_if(reference.objects.begin(),
                                                reference.objects.end(),
                                                [&](const sqlite_orm::sqlite_master& known) {
                                                    return sameObject(known, object);
                                                });
                if (found == reference.objects.end()) {
                    return ReadError{ReadErrorKind::schemaMismatch,
                                     "the file has the " + object.type + " " + object.name +
                                         ", which the format does not define"};
                }
            }
            for (std::size_t index = 0; index < reference.objects.size(); ++index) {
                const auto& known = reference.objects.at(index);
                const auto found =
                    std::find_if(objects.begin(), objects.end(), [&](const sqlite_orm::sqlite_master& object) {
                        return sameObject(known, object);
                    });
                if (found == objects.end()) {
                    return ReadError{ReadErrorKind::schemaMismatch, "the file has no " + known.type + " " + known.name};
                }
                if (known.type != "table") {
                    continue;
                }
                const auto columns = storage.pragma.table_xinfo(known.name);
                const auto& knownColumns = reference.columns.at(index);
                const bool same = columns.size() == knownColumns.size() &&
                                  std::equal(columns.begin(), columns.end(), knownColumns.begin(), sameColumn);
                if (!same) {
                    return ReadError{ReadErrorKind::schemaMismatch,
                                     "the columns of the table " + known.name + " are not the format's"};
                }
            }
            if (objects.size() != reference.objects.size()) {
                return ReadError{ReadErrorKind::schemaMismatch, "the file's schema objects are not the format's"};
            }
            return std::nullopt;
        }

        // Whether every value of a column has the storage type `type` (typeof()).
        template<class Storage, class Row, class Field>
        bool holdsOnly(Storage& storage, Field Row::* member, std::string_view type) {
            using namespace sqlite_orm;
            return storage.template count<Row>(where(is_not_equal(typeof_(member), std::string(type)))) == 0;
        }

        template<class Storage>
        bool slotRulesHoldOnlyTheirTypes(Storage& storage) {
            return holdsOnly(storage, &MapSlotRow::controller, "text") &&
                   holdsOnly(storage, &MapSlotRow::controllerLocked, "integer") &&
                   holdsOnly(storage, &MapSlotRow::factions, "text") &&
                   holdsOnly(storage, &MapSlotRow::factionHidden, "integer") &&
                   holdsOnly(storage, &MapSlotRow::difficulty, "text") &&
                   holdsOnly(storage, &MapSlotRow::difficultyLocked, "integer") &&
                   holdsOnly(storage, &MapSlotRow::startPositions, "text") &&
                   holdsOnly(storage, &MapSlotRow::teams, "text") &&
                   holdsOnly(storage, &MapSlotRow::startingObjects, "text") &&
                   holdsOnly(storage, &MapRuleRow::key, "text") && holdsOnly(storage, &MapRuleRow::value, "text");
        }

        template<class Storage>
        std::optional<ReadError> checkStorageTypes(Storage& storage, SchemaLayout schemaLayout) {
            using namespace sqlite_orm;
            const bool withMinimumEndVersion = schemaLayout != SchemaLayout::withoutMinimumEndVersion;
            const bool withSlotRules =
                schemaLayout == SchemaLayout::withSlotRules || schemaLayout == SchemaLayout::withStartingMoney;
            const bool withStartingMoney = schemaLayout == SchemaLayout::withStartingMoney;
            const bool typed =
                (!withSlotRules || slotRulesHoldOnlyTheirTypes(storage)) &&
                (!withStartingMoney || holdsOnly(storage, &MapSlotRow::startingMoney, "text")) &&
                (!withMinimumEndVersion || holdsOnly(storage, &MapInfoRow::minimumEndVersion, "text")) &&
                holdsOnly(storage, &MapInfoRow::formatVersion, "integer") &&
                holdsOnly(storage, &MapInfoRow::game, "integer") &&
                holdsOnly(storage, &MapInfoRow::converterVersion, "integer") &&
                holdsOnly(storage, &MapChunksRow::bytes, "blob") && holdsOnly(storage, &MapIniRow::name, "text") &&
                holdsOnly(storage, &MapIniRow::text, "blob") && holdsOnly(storage, &MapStringRow::label, "text") &&
                holdsOnly(storage, &MapStringRow::text, "text") && holdsOnly(storage, &MapFileRow::name, "text") &&
                holdsOnly(storage, &MapFileRow::bytes, "blob") &&
                holdsOnly(storage, &TriggerCategoryRow::name, "text") &&
                holdsOnly(storage, &TriggerVariableRow::name, "text") &&
                holdsOnly(storage, &TriggerVariableRow::type, "text") &&
                holdsOnly(storage, &TriggerVariableRow::initialValue, "text") &&
                holdsOnly(storage, &TriggerRow::name, "text") && holdsOnly(storage, &TriggerRow::category, "text") &&
                holdsOnly(storage, &TriggerRow::enabled, "integer") &&
                holdsOnly(storage, &TriggerRow::initiallyOn, "integer") &&
                holdsOnly(storage, &TriggerRow::text, "text") &&
                holdsOnly(storage, &PredefinedInitialRow::variable, "text") &&
                holdsOnly(storage, &PredefinedInitialRow::value, "text");
            if (!typed) {
                return ReadError{ReadErrorKind::badValue, "a value of the wrong type"};
            }
            const auto badFlags = storage.template count<TriggerRow>(
                where(not in(&TriggerRow::enabled, {0, 1}) or not in(&TriggerRow::initiallyOn, {0, 1})));
            if (badFlags != 0) {
                return ReadError{ReadErrorKind::badValue, "triggers: a flag that is neither 0 nor 1"};
            }
            if (withSlotRules) {
                const auto badSlotFlags = storage.template count<MapSlotRow>(
                    where(not in(&MapSlotRow::controllerLocked, {0, 1}) or not in(&MapSlotRow::factionHidden, {0, 1}) or
                          not in(&MapSlotRow::difficultyLocked, {0, 1})));
                if (badSlotFlags != 0) {
                    return ReadError{ReadErrorKind::badValue, "map_slots: a flag that is neither 0 nor 1"};
                }
            }
            if (storage.template count<MapInfoRow>() != 1 || storage.template count<MapChunksRow>() != 1) {
                return ReadError{ReadErrorKind::badValue, "map_info and map_chunks need exactly one row each"};
            }
            return std::nullopt;
        }

        // map_info's row, named column by column: a file without minimum_end_version has only the others.
        template<class Storage>
        MapInfoRow readMapInfo(Storage& storage, bool withMinimumEndVersion) {
            using namespace sqlite_orm;
            const auto rows = storage.select(
                columns(&MapInfoRow::id, &MapInfoRow::formatVersion, &MapInfoRow::game, &MapInfoRow::converterVersion));
            MapInfoRow mapInfoRow;
            std::tie(mapInfoRow.id, mapInfoRow.formatVersion, mapInfoRow.game, mapInfoRow.converterVersion) =
                rows.at(0);
            if (withMinimumEndVersion) {
                mapInfoRow.minimumEndVersion = storage.select(&MapInfoRow::minimumEndVersion).at(0);
            } else {
                // The file does not say it (version 1, or a version 2 file of before 18/12/2026): its version's.
                const FormatVersionRule formatVersionRule;
                mapInfoRow.minimumEndVersion =
                    std::string(formatVersionRule.minimumEndVersion(mapInfoRow.formatVersion));
            }
            return mapInfoRow;
        }

        // map_slots of a version 3 file, named column by column: it has no starting_money (every slot's is "").
        template<class Storage>
        std::vector<MapSlotRow> readSlotsWithoutStartingMoney(Storage& storage) {
            using namespace sqlite_orm;
            const auto rows = storage.select(columns(&MapSlotRow::position,
                                                     &MapSlotRow::controller,
                                                     &MapSlotRow::controllerLocked,
                                                     &MapSlotRow::factions,
                                                     &MapSlotRow::factionHidden,
                                                     &MapSlotRow::difficulty,
                                                     &MapSlotRow::difficultyLocked,
                                                     &MapSlotRow::startPositions,
                                                     &MapSlotRow::teams,
                                                     &MapSlotRow::startingObjects),
                                             order_by(&MapSlotRow::position));
            std::vector<MapSlotRow> mapSlots;
            mapSlots.reserve(rows.size());
            for (const auto& row: rows) {
                MapSlotRow mapSlotRow;
                std::tie(mapSlotRow.position,
                         mapSlotRow.controller,
                         mapSlotRow.controllerLocked,
                         mapSlotRow.factions,
                         mapSlotRow.factionHidden,
                         mapSlotRow.difficulty,
                         mapSlotRow.difficultyLocked,
                         mapSlotRow.startPositions,
                         mapSlotRow.teams,
                         mapSlotRow.startingObjects) = row;
                mapSlots.push_back(std::move(mapSlotRow));
            }
            return mapSlots;
        }

        template<class Storage>
        MapContent readContent(Storage& storage, SchemaLayout schemaLayout) {
            using namespace sqlite_orm;
            MapContent mapContent;
            mapContent.mapInfo = readMapInfo(storage, schemaLayout != SchemaLayout::withoutMinimumEndVersion);
            mapContent.mapChunks = storage.template get_all<MapChunksRow>().at(0);
            mapContent.mapIni = storage.template get_all<MapIniRow>(order_by(&MapIniRow::position));
            mapContent.mapStrings = storage.template get_all<MapStringRow>(order_by(&MapStringRow::position));
            mapContent.mapFiles = storage.template get_all<MapFileRow>(order_by(&MapFileRow::name));
            mapContent.triggerCategories =
                storage.template get_all<TriggerCategoryRow>(order_by(&TriggerCategoryRow::position));
            mapContent.triggerVariables =
                storage.template get_all<TriggerVariableRow>(order_by(&TriggerVariableRow::position));
            mapContent.triggers = storage.template get_all<TriggerRow>(order_by(&TriggerRow::position));
            mapContent.predefinedInitials =
                storage.template get_all<PredefinedInitialRow>(order_by(&PredefinedInitialRow::position));
            if (schemaLayout == SchemaLayout::withStartingMoney) {
                mapContent.mapSlots = storage.template get_all<MapSlotRow>(order_by(&MapSlotRow::position));
            } else if (schemaLayout == SchemaLayout::withSlotRules) {
                mapContent.mapSlots = readSlotsWithoutStartingMoney(storage);
            }
            if (schemaLayout == SchemaLayout::withSlotRules || schemaLayout == SchemaLayout::withStartingMoney) {
                mapContent.mapRules = storage.template get_all<MapRuleRow>(order_by(&MapRuleRow::key));
            }
            return mapContent;
        }

        // A version 1 file has no minimum_end_version; a version 2 one has it, or not when an END build of before
        // 18/12/2026 wrote it (version 2 was not released then); one of version 3 has it and the slot rules tables;
        // one of version 4 and above has map_slots' starting_money too.
        SchemaLayout fileSchemaLayout(ReadingStorage& storage, int userVersion) {
            if (userVersion >= FormatVersionRule::startingMoneyAndGeneralPowersVersion) {
                return SchemaLayout::withStartingMoney;
            }
            if (userVersion == FormatVersionRule::slotRulesVersion) {
                return SchemaLayout::withSlotRules;
            }
            const MinimumEndVersionColumn minimumEndVersionColumn;
            if (userVersion > Format::firstVersion && minimumEndVersionColumn.isIn(storage)) {
                return SchemaLayout::withMinimumEndVersion;
            }
            return SchemaLayout::withoutMinimumEndVersion;
        }

        ReadError sqliteError(const std::system_error& systemError) {
            if (systemError.code().category() == sqlite_orm::get_sqlite_error_category() &&
                (systemError.code().value() & 0xFF) == SQLITE_TOOBIG) {
                return ReadError{ReadErrorKind::valueTooLarge,
                                 std::string("a value is too large: ") + systemError.what()};
            }
            return ReadError{ReadErrorKind::corrupt, std::string("SQLite: ") + systemError.what()};
        }
    }

    std::variant<MapContent, ReadError> EndMapReader::read(std::string bytes, const ReadLimits& readLimits) const {
        const FileHeaderChecker fileHeaderChecker;
        if (auto readError = fileHeaderChecker.check(bytes, readLimits)) {
            return std::move(*readError);
        }
        MapContent mapContent;
        try {
            auto readError =
                openDeserializedDatabase(bytes, readLimits, [&](ReadingStorage& storage) -> std::optional<ReadError> {
                    const auto quickCheck = storage.pragma.quick_check();
                    if (quickCheck.size() != 1 || quickCheck.at(0) != "ok") {
                        return ReadError{ReadErrorKind::corrupt,
                                         "SQLite quick_check: " +
                                             (quickCheck.empty() ? std::string() : quickCheck.at(0))};
                    }
                    const int userVersion = storage.pragma.user_version();
                    if (storage.pragma.application_id() != Format::applicationId ||
                        userVersion < Format::firstVersion || userVersion > Format::version) {
                        return ReadError{ReadErrorKind::corrupt, "the header changed while it was read"};
                    }
                    const SchemaLayout schemaLayout = fileSchemaLayout(storage, userVersion);
                    if (auto schemaError = checkSchema(storage, schemaLayout)) {
                        return schemaError;
                    }
                    if (auto typeError = checkStorageTypes(storage, schemaLayout)) {
                        return typeError;
                    }
                    mapContent = readContent(storage, schemaLayout);
                    // The header's version is the content's (EndMapWriter writes both).
                    if (std::int64_t(userVersion) != mapContent.mapInfo.formatVersion) {
                        return ReadError{ReadErrorKind::badValue,
                                         "map_info: format_version " +
                                             std::to_string(mapContent.mapInfo.formatVersion) +
                                             ", the file's header says " + std::to_string(userVersion)};
                    }
                    // The version's own release, no other: one content, one file (ContentChecker below).
                    return std::nullopt;
                });
            if (readError) {
                return std::move(*readError);
            }
        } catch (const std::system_error& systemError) {
            return sqliteError(systemError);
        } catch (const std::exception& exception) {
            return ReadError{ReadErrorKind::corrupt, std::string("cannot read the file: ") + exception.what()};
        }
        const ContentChecker contentChecker;
        if (auto problem = contentChecker.check(mapContent)) {
            return ReadError{ReadErrorKind::badValue, std::move(*problem)};
        }
        return mapContent;
    }
}
