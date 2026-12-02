#pragma once

#include <cstdint>

namespace end_editor::agent {

    // What a command changed is told by these two, read before it runs and again when it is
    // answered: the editor's note serial (a new note) and the map's object revision.
    struct CommandMarks {
        std::int64_t noteSerial = 0;
        std::int64_t objectRevision = 0;

        bool operator==(const CommandMarks&) const = default;
    };
}
