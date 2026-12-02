#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // map_properties (one row, id 1): the open map's name as the game's map list shows it. map_name:
    // WorldInfo's mapName, the label of a string ("MAP:HormuzPlaytest"; "" none); list_name: what the
    // list shows for it (MapCache::addMap: the label's string, else the file name, and " (n)" on a map
    // of n start positions); list_name_source: where it came from, "map.str", "game" (the game's
    // string table, which the game looks in first), "missing" (no string: the game shows
    // MISSING: '<label>') or "file" (no label). purple: the map has a name of its own.
    struct MapPropertiesRow {
        std::int64_t id = 1;
        std::string mapName;
        std::string listName;
        std::string listNameSource;
        int startPositions = 0;
        bool purple = false;
    };
}
