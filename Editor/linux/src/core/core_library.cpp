#include "core/core_library.h"

#include <end_editor/editor_core_c.h>

namespace end_editor::client {

    bool CoreLibrary::initialize(std::string_view databasePath) {
        const std::string path{databasePath};
        return end_editor_initialize(path.c_str());
    }

    void CoreLibrary::shutdown() {
        end_editor_shutdown();
    }

    std::string CoreLibrary::databasePath() const {
        return end_editor_db_path();
    }

    std::string CoreLibrary::send(std::string_view command) {
        const std::string line{command};
        return end_editor_send(line.c_str());
    }

    void CoreLibrary::update() {
        end_editor_update();
    }

    int CoreLibrary::pendingWork() const {
        return end_editor_pending_work();
    }

    int CoreLibrary::agentPort() const {
        return end_editor_agent_port();
    }

    std::string_view CoreLibrary::sqliteVersion() const {
        return end_editor_sqlite_version();
    }
}
