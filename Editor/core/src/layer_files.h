#pragma once

#include "ini_text.h"
#include "map_strings.h"

namespace end_editor {

    // A map's own files as the editor keeps them (map_layer.h): its map.ini line for line and its
    // map.str entry for entry. What an undo step of the map's objects goes back to (map_document.h):
    // the exact text both files had.
    struct LayerFiles {
        ini::Document ini;
        MapStrings strings;
        bool operator==(const LayerFiles&) const = default;
    };
}
