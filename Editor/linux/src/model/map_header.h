#pragma once

#include "model/map_edit_state.h"

#include <cstdint>
#include <string>

namespace end_editor::client {

    // The map row without its blobs, read every tick: which map, how far its loading is, its editing state.
    struct MapHeader {
        std::string path;
        std::string name;
        std::string state;
        std::string message;
        double progress = 0;
        std::int64_t revision = -1;
        std::int64_t modelRevision = -1;
        int modelsLoaded = 0;
        int modelCount = 0;
        MapEditState mapEditState;
    };
}
