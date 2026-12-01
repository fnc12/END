#pragma once

// map_strings: the map's strings (map.str), one row per entry in file order. The text is what the
// engine's parseMapStringFile makes of the entry (escapes read, spaces stripped), each source byte
// one character as translateCopy takes it, encoded as UTF-8 (MapStringFile).

#include <cstdint>
#include <string>

namespace end_map {

    struct MapStringRow {
        std::int64_t position = 0;  // file order, 0..

        std::string label;

        std::string text;

        bool operator==(const MapStringRow&) const = default;
    };
}
