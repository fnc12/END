#pragma once

#include <string>

namespace end_editor::agent {

    // An entry of the open map's map.str (map_strings): GET /map/strings. game_label: the game's
    // string table has the label too (the game shows its text, not this one); used_by: what of the map
    // names it.
    struct MapString {
        std::string label;
        std::string text;
        bool gameLabel = false;
        std::string usedBy;

        bool operator==(const MapString&) const = default;
    };
}
