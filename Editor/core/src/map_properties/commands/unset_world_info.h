#pragma once

#include <string>

namespace end_editor {

    // "map.world_info.unset\t<key>": the value taken out of the map's WorldInfo (without mapName the
    // map list shows the file name). One undo step.
    struct UnsetWorldInfo {
        std::string key;
    };
}
