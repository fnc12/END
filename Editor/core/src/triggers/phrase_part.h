#pragma once

#include <string>

namespace end_editor {

    // A piece of a line's phrase (END-TRIGGERS-DESIGN.md 6.3): plain text (path "") or a piece of
    // the argument at `path`, which the user clicks to change it (map_trigger_parts).
    struct PhrasePart {
        std::string text;
        std::string path;  // an argument path, "" plain text
        std::string valueType;  // what the argument must be: "integer", "object_type", ...
        std::string slot;  // "argument", or "variable" for a set line's variable
        std::string textForm;  // the argument's text form
        int depth = 0;  // 1: an argument of the line itself, 2: of a call in it, ...
    };
}
