#pragma once

#include <string>

namespace end_editor {

    // A constant the argument dialog offers for a type (map_trigger_presets): area("Strait").
    struct TriggerPreset {
        std::string valueType;
        std::string label;
        std::string textForm;
    };
}
