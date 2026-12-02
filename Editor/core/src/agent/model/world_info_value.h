#pragma once

#include <string>

namespace end_editor::agent {

    // A value of the open map's WorldInfo (map_world_info): GET /map/properties. `type` as the
    // map.world_info.set command takes it (bool, int, real, string, unicode).
    struct WorldInfoValue {
        std::string key;
        std::string type;
        std::string value;

        bool operator==(const WorldInfoValue&) const = default;
    };
}
