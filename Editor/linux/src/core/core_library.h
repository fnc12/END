#pragma once

#include <string>
#include <string_view>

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
    };
}
