#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // map_strings: an entry of the open map's map.str, in file order (always purple: the map's own).
    // game_label: the game's string table has this label too, and the game looks there first, so it
    // shows its own text, not this one. used_by: what of the map names the label ("map name",
    // "DisplayName of <object>", "trigger <name>"; joined by ", "), "" nothing.
    struct MapStringEntryRow {
        std::int64_t id = 0;
        int position = 0;
        std::string label;
        std::string text;
        bool gameLabel = false;
        std::string usedBy;
    };
}
