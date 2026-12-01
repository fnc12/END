#pragma once

// map_files: the other files of a map, by name (MapFileNames): the lobby preview image, readme.txt
// and assetusage.txt.

#include <string>
#include <vector>

namespace end_map {

    struct MapFileRow {
        std::string name;

        std::vector<char> bytes;

        bool operator==(const MapFileRow&) const = default;
    };
}
