#pragma once

#include <string>

namespace end_editor::agent {

    // A checker error in one trigger: the line's path and where it is in the trigger's text.
    struct TriggerLineError {
        std::string linePath;
        int line = 0;
        int column = 0;
        int length = 0;
        std::string message;

        bool operator==(const TriggerLineError&) const = default;
    };
}
