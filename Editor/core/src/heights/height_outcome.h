#pragma once

#include <string>

namespace end_editor {

    // What a height edit did: whether it changed the map, and the note the user sees (`error` when it was
    // refused).
    struct HeightOutcome {
        bool done = false;
        std::string note;
        bool error = false;

        bool operator==(const HeightOutcome&) const = default;
    };
}
