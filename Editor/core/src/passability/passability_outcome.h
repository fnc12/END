#pragma once

#include <string>

namespace end_editor {

    // What a passability edit did: whether it changed the map, and the note the user sees (`error` when it was
    // refused).
    struct PassabilityOutcome {
        bool done = false;
        std::string note;
        bool error = false;

        bool operator==(const PassabilityOutcome&) const = default;
    };
}
