#pragma once

#include <cstdint>

namespace end_editor::agent {

    // What a command changed is told by these, read before it runs and again when it is answered:
    // the editor's note serial (a new note), the map's object and polygon trigger revisions.
    struct CommandMarks {
        std::int64_t noteSerial = 0;
        std::int64_t objectRevision = 0;
        std::int64_t polygonRevision = 0;

        bool operator==(const CommandMarks&) const = default;
    };
}
