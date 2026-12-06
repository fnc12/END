#pragma once

#include <string>

namespace end_editor {

    // "map.ini.set\t<text>": the map's whole map.ini (its own objects, weapons, command sets...)
    // replaced by the text (line breaks written \n in the command; "" leaves no objects). The objects
    // are worked out again from it, as after any edit of the layer. One undo step.
    struct SetMapIni {
        std::string text;
    };
}
