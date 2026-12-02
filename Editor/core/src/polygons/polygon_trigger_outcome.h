#pragma once

#include <string>

namespace end_editor {

    // What a polygon trigger edit did: whether it changed something, and the note the user sees
    // (`error` when it was refused).
    struct PolygonTriggerOutcome {
        bool done = false;
        std::string note;
        bool error = false;

        bool operator==(const PolygonTriggerOutcome&) const = default;
    };
}
