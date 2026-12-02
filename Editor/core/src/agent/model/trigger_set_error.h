#pragma once

#include <string>

namespace end_editor::agent {

    // A checker error of the trigger set: what it is about (a trigger, a variable), the line's path
    // and where it is in the trigger's text.
    struct TriggerSetError {
        std::string subject;
        std::string linePath;
        int line = 0;
        int column = 0;
        std::string message;

        bool operator==(const TriggerSetError&) const = default;
    };
}
