#pragma once

// map_ini: the per-map INI layer, one row per file in the engine's load order (map.ini, then
// solo.ini). The text is kept as bytes (a blob): the engine's INI parser reads bytes, and every byte
// of the source file survives, a zero byte included.

#include <cstdint>
#include <string>
#include <vector>

namespace end_map {

    struct MapIniRow {
        std::int64_t position = 0;  // the load order, 0..

        std::string name;  // MapFileNames::mapIni or MapFileNames::soloIni

        std::vector<char> text;

        bool operator==(const MapIniRow&) const = default;
    };
}
