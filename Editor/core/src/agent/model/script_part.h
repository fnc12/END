#pragma once

#include <string>

namespace end_editor::agent {

    // A part of a script line's sentence: text, or a parameter's value (with its type and what it
    // stores).
    struct ScriptPart {
        std::string text;
        bool value = false;
        std::string parameterType;  // a value's only
        std::string raw;  // a value's only

        bool operator==(const ScriptPart&) const = default;
    };
}
