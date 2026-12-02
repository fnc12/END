#pragma once

#include <string>

namespace end_editor::agent {

    // A part of a trigger line's phrase: plain text (no path), or a piece of the argument at `path`
    // with its type, slot and text form.
    struct TriggerPart {
        std::string text;
        std::string path;
        std::string valueType;
        std::string slot;
        std::string textForm;

        bool operator==(const TriggerPart&) const = default;
    };
}
