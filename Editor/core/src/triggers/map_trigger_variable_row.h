#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // map_trigger_variables: A variable of the map: name, type and initial value (text form). Never purple: the game has
    // no such variable to compare with (END-TRIGGERS-DESIGN.md 12.1).
    struct MapTriggerVariableRow {
        std::int64_t id = 0;
        int position = 0;
        std::string name;
        std::string type;
        std::string initialValue;
        std::string error;
        bool purple = false;
    };
}
