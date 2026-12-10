#pragma once

#include "model/map_edit_state.h"
#include "model/map_scene.h"
#include "model/map_scripts.h"
#include "storage.h"

#include <string>
#include <vector>

namespace end_editor::client {

    // Another map row revision: another map (or none), loading, ready or failed; its scene once it is ready.
    struct OpenedMap {
        std::string state;
        std::string message;
        double progress = 0;
        int modelCount = 0;
        MapScene mapScene;
        std::vector<std::string> warnings;
        MapEditState mapEditState;
        std::vector<MapPlayerRow> players;
        MapScripts scripts;
    };
}
