#pragma once

#include <string>

namespace end_editor {

    // "map.str.delete\t<label>": the entry taken out of the map's map.str. One undo step.
    struct DeleteMapString {
        std::string label;
    };
}
