#pragma once

// The END map file's tables (END-TRIGGERS-DESIGN.md 7.2) in sqlite_orm, defined once: the writer
// creates them, the reader checks a file against them. Column order is the canonical stream's
// (canonical_stream.h). Free functions with their bodies here: they return sqlite_orm's deduced
// storage types, which exist only where the body is seen.

#include "end_map/map_content.h"

#include <sqlite_orm/sqlite_orm.h>

#include <string>
#include <utility>

namespace end_map {

    // map_info of a file of a format version above Format::firstVersion: minimum_end_version is its last column.
    inline auto mapInfoTable() {
        using namespace sqlite_orm;
        return make_table("map_info",
                          make_column("id", &MapInfoRow::id, primary_key()),
                          make_column("format_version", &MapInfoRow::formatVersion),
                          make_column("game", &MapInfoRow::game),
                          make_column("converter_version", &MapInfoRow::converterVersion),
                          make_column("minimum_end_version", &MapInfoRow::minimumEndVersion, default_value("")));
    }

    // map_info of a version 1 file: without minimum_end_version, so a version 1 file stays byte for byte as before.
    inline auto firstVersionMapInfoTable() {
        using namespace sqlite_orm;
        return make_table("map_info",
                          make_column("id", &MapInfoRow::id, primary_key()),
                          make_column("format_version", &MapInfoRow::formatVersion),
                          make_column("game", &MapInfoRow::game),
                          make_column("converter_version", &MapInfoRow::converterVersion));
    }

    template<class MapInfoTable>
    auto schemaTables(MapInfoTable mapInfoTable) {
        using namespace sqlite_orm;
        return std::make_tuple(std::move(mapInfoTable),
                               make_table("map_chunks",
                                          make_column("id", &MapChunksRow::id, primary_key()),
                                          make_column("bytes", &MapChunksRow::bytes)),
                               make_table("map_ini",
                                          make_column("position", &MapIniRow::position, primary_key()),
                                          make_column("name", &MapIniRow::name),
                                          make_column("text", &MapIniRow::text)),
                               make_table("map_strings",
                                          make_column("position", &MapStringRow::position, primary_key()),
                                          make_column("label", &MapStringRow::label),
                                          make_column("text", &MapStringRow::text)),
                               make_table("map_files",
                                          make_column("name", &MapFileRow::name, primary_key()),
                                          make_column("bytes", &MapFileRow::bytes)),
                               make_table("trigger_categories",
                                          make_column("position", &TriggerCategoryRow::position, primary_key()),
                                          make_column("name", &TriggerCategoryRow::name)),
                               make_table("trigger_variables",
                                          make_column("position", &TriggerVariableRow::position, primary_key()),
                                          make_column("name", &TriggerVariableRow::name),
                                          make_column("type", &TriggerVariableRow::type),
                                          make_column("initial_value", &TriggerVariableRow::initialValue)),
                               make_table("triggers",
                                          make_column("position", &TriggerRow::position, primary_key()),
                                          make_column("name", &TriggerRow::name),
                                          make_column("category", &TriggerRow::category),
                                          make_column("enabled", &TriggerRow::enabled),
                                          make_column("initially_on", &TriggerRow::initiallyOn),
                                          make_column("text", &TriggerRow::text)),
                               make_table("predefined_initials",
                                          make_column("position", &PredefinedInitialRow::position, primary_key()),
                                          make_column("variable", &PredefinedInitialRow::variable),
                                          make_column("value", &PredefinedInitialRow::value)));
    }

    // map_rules, from format version 3 on (FormatVersionRule::slotRulesVersion).
    inline auto mapRulesTable() {
        using namespace sqlite_orm;
        return make_table("map_rules",
                          make_column("key", &MapRuleRow::key, primary_key()),
                          make_column("value", &MapRuleRow::value));
    }

    // The tables of format version 3 (FormatVersionRule::slotRulesVersion), after schemaTables': map_slots without
    // starting_money, so a version 3 file stays byte for byte as before the column.
    inline auto slotRulesTables() {
        using namespace sqlite_orm;
        return std::make_tuple(make_table("map_slots",
                                          make_column("position", &MapSlotRow::position, primary_key()),
                                          make_column("controller", &MapSlotRow::controller),
                                          make_column("controller_locked", &MapSlotRow::controllerLocked),
                                          make_column("factions", &MapSlotRow::factions),
                                          make_column("faction_hidden", &MapSlotRow::factionHidden),
                                          make_column("difficulty", &MapSlotRow::difficulty),
                                          make_column("difficulty_locked", &MapSlotRow::difficultyLocked),
                                          make_column("start_positions", &MapSlotRow::startPositions),
                                          make_column("teams", &MapSlotRow::teams),
                                          make_column("starting_objects", &MapSlotRow::startingObjects)),
                               mapRulesTable());
    }

    // The tables of format version 4 and above (FormatVersionRule::startingMoneyAndGeneralPowersVersion), after
    // schemaTables': map_slots with starting_money as its last column.
    inline auto startingMoneySlotRulesTables() {
        using namespace sqlite_orm;
        return std::make_tuple(make_table("map_slots",
                                          make_column("position", &MapSlotRow::position, primary_key()),
                                          make_column("controller", &MapSlotRow::controller),
                                          make_column("controller_locked", &MapSlotRow::controllerLocked),
                                          make_column("factions", &MapSlotRow::factions),
                                          make_column("faction_hidden", &MapSlotRow::factionHidden),
                                          make_column("difficulty", &MapSlotRow::difficulty),
                                          make_column("difficulty_locked", &MapSlotRow::difficultyLocked),
                                          make_column("start_positions", &MapSlotRow::startPositions),
                                          make_column("teams", &MapSlotRow::teams),
                                          make_column("starting_objects", &MapSlotRow::startingObjects),
                                          make_column("starting_money", &MapSlotRow::startingMoney)),
                               mapRulesTable());
    }

    // The tables (map_info with minimum_end_version, the slot rules tables of version 4) plus SQLite's schema table
    // (sqlite_master), which the reader reads to check the file. Never synced: a storage of these only reads. A file
    // without minimum_end_version (version 1, or a version 2 file of before 18/12/2026) is read with queries that do
    // not name that column (MinimumEndVersionColumn says whether the file has it); one of a version below 3 with none
    // that names the slot rules tables; one of version 3 with none that names starting_money.
    inline auto makeReadingStorage(std::string path,
                                   sqlite_orm::connection_control connectionControl,
                                   sqlite_orm::internal::on_open_spec onOpenSpec) {
        return sqlite_orm::make_storage(std::move(path),
                                        std::move(connectionControl),
                                        std::move(onOpenSpec),
                                        sqlite_orm::make_sqlite_schema_table(),
                                        schemaTables(mapInfoTable()),
                                        startingMoneySlotRulesTables());
    }

    using ReadingStorage = decltype(makeReadingStorage(std::string(),
                                                       sqlite_orm::connection_control{},
                                                       sqlite_orm::internal::on_open_spec{}));

    // The tables of a new file, map_info as mapInfoTable or firstVersionMapInfoTable; sync_schema creates them.
    template<class MapInfoTable>
    auto makeWritingStorage(MapInfoTable mapInfoTable,
                            std::string path,
                            sqlite_orm::connection_control connectionControl,
                            sqlite_orm::internal::on_open_spec onOpenSpec) {
        return sqlite_orm::make_storage(std::move(path),
                                        std::move(connectionControl),
                                        std::move(onOpenSpec),
                                        schemaTables(std::move(mapInfoTable)));
    }

    // The tables of a new file of format version 3: map_info as mapInfoTable, then the slot rules tables.
    inline auto makeSlotRulesWritingStorage(std::string path,
                                            sqlite_orm::connection_control connectionControl,
                                            sqlite_orm::internal::on_open_spec onOpenSpec) {
        return sqlite_orm::make_storage(std::move(path),
                                        std::move(connectionControl),
                                        std::move(onOpenSpec),
                                        schemaTables(mapInfoTable()),
                                        slotRulesTables());
    }

    using SlotRulesWritingStorage = decltype(makeSlotRulesWritingStorage(std::string(),
                                                                         sqlite_orm::connection_control{},
                                                                         sqlite_orm::internal::on_open_spec{}));

    // The tables of a new file of format version 4 and above: as version 3's, map_slots with starting_money.
    inline auto makeStartingMoneyWritingStorage(std::string path,
                                                sqlite_orm::connection_control connectionControl,
                                                sqlite_orm::internal::on_open_spec onOpenSpec) {
        return sqlite_orm::make_storage(std::move(path),
                                        std::move(connectionControl),
                                        std::move(onOpenSpec),
                                        schemaTables(mapInfoTable()),
                                        startingMoneySlotRulesTables());
    }

    using StartingMoneyWritingStorage = decltype(makeStartingMoneyWritingStorage(std::string(),
                                                                                 sqlite_orm::connection_control{},
                                                                                 sqlite_orm::internal::on_open_spec{}));
}
