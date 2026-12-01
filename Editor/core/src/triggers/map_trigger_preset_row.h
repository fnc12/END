#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // map_trigger_presets: The argument dialog's presets of a type: constants that name something of the map or the game
    // (its areas, the object types with an oil income, players, string labels, triggers, true and
    // false), as a label and the text to set.
    struct MapTriggerPresetRow {
        std::int64_t id = 0;
        std::string valueType;
        std::string label;
        std::string textForm;
    };
}
