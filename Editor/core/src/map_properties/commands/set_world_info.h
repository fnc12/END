#pragma once

#include "data_chunk.h"

namespace end_editor {

    // "map.world_info.set\t<key>\t<bool|int|real|string|unicode>\t<value>": a value of the map's
    // WorldInfo (the engine's world dictionary, MapObject::getWorldDict(), in the map's WorldInfo
    // chunk) set or added, e.g. mapName, the label the game's map list shows the map by. One undo step.
    struct SetWorldInfo {
        DictValue value;
    };
}
