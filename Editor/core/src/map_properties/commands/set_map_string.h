#pragma once

#include <string>

namespace end_editor {

    // "map.str.set\t<label>\t<text>": an entry of the map's string file (map.str) added, or its text
    // changed (a line break in the text is written \n in the command). One undo step.
    struct SetMapString {
        std::string label;
        std::string text;
    };
}
