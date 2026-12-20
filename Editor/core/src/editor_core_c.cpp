#include "end_editor/editor_core_c.h"

#include "editor_core.h"
#include "pinned_sqlite.h"

#include "end_triggers/highlighter.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

namespace {
    std::unique_ptr<end_editor::EditorCore> core;
    std::string lastResult;

    // END_EDITOR_AGENT=1 (or "on") starts the agent server on its default port, a number on that
    // port; unset, "", "0" or "off" leaves it off (README "Agent server").
    void startAgentFromEnvironment() {
        const char* value = std::getenv("END_EDITOR_AGENT");
        if (!value) {
            return;
        }
        const std::string_view setting(value);
        if (setting.empty() || setting == "0" || setting == "off") {
            return;
        }
        std::string command = "agent.start";
        if (setting != "1" && setting != "on") {
            command += '\t';
            command += setting;
        }
        const auto result = core->send(command);
        if (result.empty()) {
            std::fprintf(stderr, "END Editor: agent server on http://127.0.0.1:%u\n", unsigned(core->agentPort()));
        } else {
            std::fprintf(stderr, "END Editor: END_EDITOR_AGENT=%s: %s\n", value, result.c_str());
        }
    }
}

extern "C" {

const char* end_editor_get_version(void) {
    return "0.1.0";
}

const char* end_editor_sqlite_version(void) {
    return END_SQLITE_PINNED_VERSION;
}

bool end_editor_initialize(const char* db_path) {
    if (core) {
        return false;
    }
    if (const auto mismatch = end_editor::pinnedSqliteMismatch(); !mismatch.empty()) {
        std::fprintf(stderr, "END Editor: wrong SQLite: %s\n", mismatch.c_str());
        return false;
    }
    std::string path = db_path ? db_path : "";
    try {
        if (path.empty()) {
            path = (std::filesystem::temp_directory_path() / "end-editor.sqlite").string();
        }
        core = std::make_unique<end_editor::EditorCore>(path);
        startAgentFromEnvironment();
        return true;
    } catch (const std::exception&) {
        core.reset();
        return false;
    }
}

void end_editor_shutdown(void) {
    core.reset();
}

const char* end_editor_db_path(void) {
    return core ? core->dbPath().c_str() : "";
}

const char* end_editor_send(const char* command) {
    if (!core) {
        lastResult = "error:not_initialized";
    } else if (!command) {
        lastResult = "error:null_command";
    } else {
        try {
            lastResult = core->send(command);
        } catch (const std::exception&) {
            lastResult = "error:exception";
        }
    }
    return lastResult.c_str();
}

void end_editor_update(void) {
    if (!core) {
        return;
    }
    try {
        core->update();
    } catch (const std::exception&) {
        // The store could not be written; the status row keeps the last state the client saw.
    }
}

int end_editor_pending_work(void) {
    return core ? int(core->pendingJobCount()) : 0;
}

int end_editor_agent_port(void) {
    return core ? int(core->agentPort()) : 0;
}

void end_editor_allow_official_map_saves(void) {
    if (core) {
        core->allowOfficialMapSaves();
    }
}

int end_editor_trigger_tokens(const char* text, int length, EndEditorTriggerToken* tokens, int capacity) {
    if (!text || length <= 0) {
        return 0;
    }
    try {
        const etg::Highlighter highlighter;
        const auto highlightTokens = highlighter.highlight(std::string_view(text, std::size_t(length)));
        const std::size_t written =
            tokens && capacity > 0 ? std::min(highlightTokens.size(), std::size_t(capacity)) : 0;
        for (std::size_t index = 0; index < written; ++index) {
            const etg::HighlightToken& highlightToken = highlightTokens.at(index);
            tokens[index] = EndEditorTriggerToken{std::uint32_t(highlightToken.highlightKind),
                                                  highlightToken.byteStart,
                                                  highlightToken.byteLength,
                                                  highlightToken.utf16Start,
                                                  highlightToken.utf16Length,
                                                  highlightToken.characterStart,
                                                  highlightToken.characterLength};
        }
        return int(highlightTokens.size());
    } catch (const std::exception&) {
        return 0;
    }
}

const char* end_editor_trigger_token_kind_name(int kind) {
    if (kind < 0 || std::size_t(kind) >= etg::highlightKindNames.size()) {
        return "";
    }
    // The names are string literals: their data ends with a NUL.
    return etg::highlightKindNames.at(std::size_t(kind)).data();
}
}
