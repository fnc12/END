#pragma once

#include <string>

namespace end_editor::agent {

    // A variable of the map's triggers: its name, type, initial value (text form) and first error.
    struct TriggerVariable {
        std::string name;
        std::string type;
        std::string initialValue;
        std::string error;
        bool purple = false;

        bool operator==(const TriggerVariable&) const = default;
    };
}
