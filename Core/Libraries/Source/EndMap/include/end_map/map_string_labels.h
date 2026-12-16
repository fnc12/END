#pragma once

// The labels of a map's own strings (map.str, in an END map map_strings) that the game's map dialog shows
// next to the map's name: who made the map and what it is (16/12/2026, the owner: "where can I see the map's
// description?"). A map's text lives in its strings like its name (WorldInfo's mapName names the name's label),
// so an EA map with a map.str next to it can have them too, and nothing in the file's format changes. The
// labels are fixed: a map has one description and one author.

#include <string_view>

namespace end_map {

    struct MapStringLabels {
        // What the map is, a few sentences; "\n" in map.str starts a new line.
        static constexpr std::string_view description = "MAP:Description";

        // Who made the map.
        static constexpr std::string_view author = "MAP:Author";
    };
}
