#pragma once

#include "end_links/map_link_mode.h"

#include <string>

namespace end_links {

    // endrts://map/<owner>/<map>[?mode=skirmish|online], parsed (MapLinkParser). The owner and the
    // map are names MapNameRules accepts, so they are safe in a URL and in a file path.
    struct MapLink {
        std::string owner;

        std::string map;

        MapLinkMode mode = MapLinkMode::skirmish;

        bool operator==(const MapLink&) const = default;
    };

}
