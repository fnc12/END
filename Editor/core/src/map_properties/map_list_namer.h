#pragma once

#include "map_properties/map_list_name.h"
#include "map_strings.h"
#include "string_table.h"

#include <string_view>

namespace end_editor {

    // The name the game's map list shows for a map, worked out like MapCache::addMap: the string of
    // WorldInfo's mapName label (GameTextManager::fetch: the game's string table first, then the map's
    // strings, else "MISSING: '<label>'"), or without a label the file name; " (n)" after it on a map
    // of two or more start positions.
    class MapListNamer {
      public:
        MapListName name(std::string_view label,
                         const MapStrings& mapStrings,
                         const StringTable& gameStrings,
                         std::string_view fileName,
                         int startPositions) const;
    };
}
