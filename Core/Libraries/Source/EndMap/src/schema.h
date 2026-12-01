#pragma once

// The END map file's tables (END-TRIGGERS-DESIGN.md 7.2) in sqlite_orm, defined once: the writer
// creates them, the reader checks a file against them. Column order is the canonical stream's
// (canonical_stream.h).

#include "end_map/map_content.h"

#include <sqlite_orm/sqlite_orm.h>

#include <string>
#include <utility>

namespace end_map {

    class Schema {
      public:
        static auto tables() {
            using namespace sqlite_orm;
            return std::make_tuple(make_table("map_info",
                                              make_column("id", &MapInfoRow::id, primary_key()),
                                              make_column("format_version", &MapInfoRow::formatVersion),
                                              make_column("game", &MapInfoRow::game),
                                              make_column("converter_version", &MapInfoRow::converterVersion)),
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

        // The tables plus SQLite's schema table (sqlite_master), which the reader reads to check the
        // file. Never synced: a storage of these only reads.
        static auto makeReadingStorage(std::string path,
                                       sqlite_orm::connection_control connectionControl,
                                       sqlite_orm::internal::on_open_spec onOpenSpec) {
            return sqlite_orm::make_storage(std::move(path),
                                            std::move(connectionControl),
                                            std::move(onOpenSpec),
                                            sqlite_orm::make_sqlite_schema_table(),
                                            tables());
        }

        static auto makeWritingStorage(std::string path,
                                       sqlite_orm::connection_control connectionControl,
                                       sqlite_orm::internal::on_open_spec onOpenSpec) {
            return sqlite_orm::make_storage(std::move(path),
                                            std::move(connectionControl),
                                            std::move(onOpenSpec),
                                            tables());
        }
    };
}
