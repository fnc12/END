#pragma once

// The names of a map's own files in map_ini and map_files: the only ones format version 1 knows.
// They do not depend on the map's name (the preview of Maps/x/x.map is x.tga on disk), so renaming
// a map does not change its content.

#include <string_view>

namespace end_map {

    struct MapFileNames {
        static constexpr std::string_view mapIni = "map.ini";

        static constexpr std::string_view soloIni = "solo.ini";

        static constexpr std::string_view preview = "preview.tga";

        static constexpr std::string_view readme = "readme.txt";

        static constexpr std::string_view assetUsage = "assetusage.txt";
    };
}
