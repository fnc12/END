#pragma once

#include <string>

namespace end_editor {

    // A map's name in the game's map list, and where it came from (MapPropertiesRow::listNameSource):
    // "map.str", "game", "missing" or "file".
    struct MapListName {
        std::string text;
        std::string source;

        bool operator==(const MapListName&) const = default;
    };
}
