#pragma once

// What a database's schema is, as the reader compares it: its objects (type, name, table; not the
// SQL text, which depends on the sqlite_orm version that wrote it), and each table's columns as
// PRAGMA table_xinfo reports them, in the objects' order (empty for an index).

#include <sqlite_orm/sqlite_orm.h>

#include <vector>

namespace end_map {

    struct SchemaDescription {
        std::vector<sqlite_orm::sqlite_master> objects;

        std::vector<std::vector<sqlite_orm::table_xinfo>> columns;
    };
}
