#pragma once

#include <string>

namespace end_editor {

    // What a trigger edit did: refused with the reason the user sees, or done with what it did
    // (the undo step's name).
    struct TriggerEditResult {
        std::string error;  // "" done
        std::string done;
    };
}
