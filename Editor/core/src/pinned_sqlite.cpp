#include "pinned_sqlite.h"

#include <sqlite3.h>

#include <cstring>
#include <string_view>

static_assert(SQLITE_VERSION_NUMBER == END_SQLITE_PINNED_VERSION_NUMBER,
              "sqlite3.h is not the pinned SQLite's header (cmake/sqlite.cmake)");

namespace end_editor {

    std::string pinnedSqliteMismatch() {
        std::string result;
        const auto add = [&result](std::string_view what) {
            if (!result.empty()) {
                result += "; ";
            }
            result += what;
        };
        const std::string_view linked = sqlite3_libversion();
        if (linked != END_SQLITE_PINNED_VERSION || sqlite3_libversion_number() != END_SQLITE_PINNED_VERSION_NUMBER) {
            add("SQLite ");
            result += linked;
            result += " is linked, the pinned release is " END_SQLITE_PINNED_VERSION " (cmake/sqlite.cmake)";
        }
        if (std::strcmp(sqlite3_sourceid(), SQLITE_SOURCE_ID) != 0) {
            add("the linked SQLite's source id differs from its header's");
        }
        // The pinned build's own options: a system or other build of the same version has other ones.
        for (const char* option: {"DQS=0", "DEFAULT_FOREIGN_KEYS", "OMIT_LOAD_EXTENSION", "THREADSAFE=1"}) {
            if (!sqlite3_compileoption_used(option)) {
                add("the linked SQLite is not built with SQLITE_");
                result += option;
            }
        }
        return result;
    }

}
