#pragma once

#include <end_editor/editor_core_c.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace end_editor::client {

    // The editor core's C ABI (core/include/end_editor/editor_core_c.h), as the client calls it. The core is not
    // thread safe: every call runs on the core's own thread (CoreQueue), never the UI thread.
    class CoreLibrary {
      public:
        // Opens (creates) the store at the path; false when the core cannot start (the reason is on stderr).
        bool initialize(std::string_view databasePath);

        void shutdown();

        // The SQLite file the client reads with its own read-only connection.
        std::string databasePath() const;

        // Queues a command: "" accepted, else "error:<code>".
        std::string send(std::string_view command);

        void update();

        int pendingWork() const;

        // The agent server's port, 0 when it is off.
        int agentPort() const;

        // The pinned SQLite release the core is built with ("3.54.1").
        std::string_view sqliteVersion() const;

        // The tokens of a trigger's text form, as the core's own parser reads it (end_editor_trigger_tokens): what the
        // text view colors. A pure function of the core, any thread, no initialize needed.
        std::vector<EndEditorTriggerToken> triggerTokens(std::string_view text) const;

        // A token kind's name ("keyword", "event", "comment"...), "" for none.
        std::string_view triggerTokenKindName(std::uint32_t kind) const;
    };
}
