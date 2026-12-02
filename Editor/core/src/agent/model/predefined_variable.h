#pragma once

#include <string>

namespace end_editor::agent {

    // A predefined variable with its key (map_predefined_variables): its reference, label, the
    // engine's default and the map's initial value.
    struct PredefinedVariable {
        std::string reference;
        std::string label;
        std::string defaultValue;
        std::string initialValue;
        std::string error;
        bool purple = false;

        bool operator==(const PredefinedVariable&) const = default;
    };
}
