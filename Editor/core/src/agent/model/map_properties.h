#pragma once

#include "agent/model/world_info_value.h"

#include <string>
#include <vector>

namespace end_editor::agent {

    // The open map's properties (map_properties, map_world_info): GET /map/properties. map_name is
    // WorldInfo's mapName (a string label), list_name what the game's map list shows for the map and
    // list_name_source where that came from ("map.str", "game", "missing", "file").
    struct MapProperties {
        std::string mapName;
        std::string listName;
        std::string listNameSource;
        int startPositions = 0;
        bool purple = false;
        std::vector<WorldInfoValue> worldInfo;

        bool operator==(const MapProperties&) const = default;
    };
}
