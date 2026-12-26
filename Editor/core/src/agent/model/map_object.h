#pragma once

#include <cstdint>
#include <string>

namespace end_editor::agent {

    // An object placed on the open map (map_objects): GET /map/objects.
    struct MapObject {
        std::int64_t id = 0;
        std::string templateName;
        std::string kind;
        double x = 0;
        double y = 0;
        double z = 0;
        double height = 0;
        double angle = 0;
        std::string owner;
        int flags = 0;
        int start = 0;
        std::string side;  // its objectForSide, "" every side
        bool hidden = false;  // by the view's side filter (view.side)

        bool operator==(const MapObject&) const = default;
    };
}
