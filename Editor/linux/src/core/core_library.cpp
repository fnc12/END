#include "core/core_library.h"

#include <end_editor/editor_core_c.h>

#include <algorithm>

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

    std::vector<EndEditorTriggerToken> CoreLibrary::triggerTokens(std::string_view text) const {
        std::vector<EndEditorTriggerToken> tokens(64);
        for (;;) {
            const int count =
                end_editor_trigger_tokens(text.data(), int(text.size()), tokens.data(), int(tokens.size()));
            if (count <= int(tokens.size())) {
                tokens.resize(std::size_t(std::max(count, 0)));
                return tokens;
            }
            tokens.resize(std::size_t(count));
        }
    }

    std::string_view CoreLibrary::triggerTokenKindName(std::uint32_t kind) const {
        return end_editor_trigger_token_kind_name(int(kind));
    }
}
