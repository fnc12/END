#pragma once

#include <string>

namespace end_editor {

    // What a texture edit did: whether it changed the map, and the note the user sees (`error` when it was
    // refused).
    struct TextureOutcome {
        bool done = false;
        std::string note;
        bool error = false;

        bool operator==(const TextureOutcome&) const = default;
    };
}
